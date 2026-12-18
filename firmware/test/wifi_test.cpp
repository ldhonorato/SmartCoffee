#include <cassert>
#include <cstdio>
#include <vector>
#include "coffee/network/WifiManager.h"

using namespace coffee;

struct FakeDriver : WifiDriver {
    LinkStatus status = LinkStatus::Pending;
    ScanStatus scanning = ScanStatus::Running;
    std::vector<ScanNetwork> scanOutput;
    int apStarts = 0, staStarts = 0, scanStarts = 0, scanPolls = 0, scanStops = 0;
    bool apStartSucceeds = true, scanStartSucceeds = true;

    bool startAp(const std::string&, const std::string&) override {
        ++apStarts;
        return apStartSucceeds;
    }
    bool startSta(const NetworkConfig&) override {
        ++staStarts;
        status = LinkStatus::Pending;
        return true;
    }
    void stopSta() override { status = LinkStatus::Pending; }
    LinkStatus link() override { return status; }
    bool startScan() override {
        ++scanStarts;
        return scanStartSucceeds;
    }
    ScanStatus pollScan(std::vector<ScanNetwork>& out) override {
        ++scanPolls;
        if (scanning == ScanStatus::Done) out = scanOutput;
        return scanning;
    }
    void stopScan() override { ++scanStops; }
};

int main() {
    const NetworkConfig net{"casa", "senha-correta"};
    {
        // AP exige senha; falha real do driver não é reportada como configuração inválida.
        FakeDriver d;
        WifiManager open(d, "AP", ""), shortPw(d, "AP", "1234567"), ok(d, "AP", "12345678");
        assert(open.begin() == Result::Invalid && shortPw.begin() == Result::Invalid && d.apStarts == 0);
        assert(ok.begin() == Result::Ok && ok.apActive() && d.apStarts == 1);
        assert(ok.connect({"", ""}) == Result::Invalid);
        assert(ok.connect({"casa", "curta"}) == Result::Invalid);

        FakeDriver failedDriver;
        failedDriver.apStartSucceeds = false;
        WifiManager apFailure(failedDriver, "AP", "12345678");
        assert(apFailure.begin() == Result::Failed && !apFailure.apActive());
    }
    {
        // Timeout de conexão e recuo exponencial limitado.
        FakeDriver d;
        WifiManager w(d, "AP", "12345678");
        assert(w.connect(net) == Result::Ok);
        uint32_t t = 0;
        w.tick(t);
        const uint32_t waits[] = {5000, 10000, 20000, 40000, 60000, 60000};
        for (uint32_t wait : waits) {
            const int starts = d.staStarts;
            w.tick(t += 14999); assert(w.state() == StaState::Connecting);
            w.tick(t += 1);     assert(w.lastError() == WifiError::Timeout);
            w.tick(t += wait - 1); assert(d.staStarts == starts);
            w.tick(t += 1);        assert(d.staStarts == starts + 1);
        }
    }
    {
        // Senha errada, rede ausente, queda e reconexão com overflow do relógio.
        FakeDriver d;
        WifiManager w(d, "AP", "12345678");
        uint32_t t = 0xfffffff0u;
        w.connect(net); w.tick(t);
        d.status = LinkStatus::AuthFailed; w.tick(t += 10);
        assert(w.lastError() == WifiError::AuthFailed && w.state() == StaState::Waiting);
        w.tick(t += 5000);
        d.status = LinkStatus::NotFound; w.tick(t += 10);
        assert(w.lastError() == WifiError::NotFound);
        w.tick(t += 10000);
        d.status = LinkStatus::Connected; w.tick(t += 10);
        assert(w.state() == StaState::Connected && w.lastError() == WifiError::None);
        d.status = LinkStatus::Disconnected; w.tick(t += 10);
        assert(w.lastError() == WifiError::Lost);
        w.tick(t += 4999); assert(w.state() == StaState::Waiting);
        w.tick(t += 1);    assert(w.state() == StaState::Connecting);  // recuo voltou a 5 s
    }
    {
        // Scan conclui de forma assíncrona e publica os resultados somente ao concluir.
        FakeDriver d;
        d.scanOutput = {{"rede-2g", -48, true}, {"rede-aberta", -73, false}};
        WifiManager w(d, "AP", "12345678");
        assert(w.scan() == Result::Ok && w.scan() == Result::Busy);
        w.connect(net);
        w.tick(100);
        assert(d.staStarts == 0 && w.scanStatus() == ScanStatus::Running);
        d.scanning = ScanStatus::Done;
        w.tick(10099);
        assert(w.scanStatus() == ScanStatus::Done);
        assert(w.scanResults().size() == 2);
        assert(w.scanResults()[0].ssid == "rede-2g");
        assert(w.scanResults()[0].rssi == -48 && w.scanResults()[0].secured);
        assert(w.scanResults()[1].ssid == "rede-aberta" && !w.scanResults()[1].secured);
        assert(d.staStarts == 1); // conexão foi iniciada após a conclusão do scan
    }
    {
        // Falha imediata ao iniciar scan é distinta de Busy e deixa resultados vazios.
        FakeDriver d;
        d.scanStartSucceeds = false;
        WifiManager w(d, "AP", "12345678");
        assert(w.scan() == Result::Failed);
        assert(w.scanStatus() == ScanStatus::Failed);
        assert(w.scanResults().empty());
        assert(d.scanStarts == 1 && d.scanPolls == 0);
    }
    {
        // Falha reportada durante o polling também descarta resultados parciais.
        FakeDriver d;
        WifiManager w(d, "AP", "12345678");
        assert(w.scan() == Result::Ok);
        w.tick(100);
        d.scanning = ScanStatus::Failed;
        w.tick(101);
        assert(w.scanStatus() == ScanStatus::Failed && w.scanResults().empty());
    }
    {
        // Timeout vence inclusive se o driver já reportar Done no primeiro tick após o prazo.
        FakeDriver d;
        d.scanOutput = {{"resultado-atrasado", -50, true}};
        WifiManager w(d, "AP", "12345678");
        assert(w.scan() == Result::Ok);
        w.tick(100); // início da contagem
        d.scanning = ScanStatus::Done;
        w.tick(10100);
        assert(w.scanStatus() == ScanStatus::Failed);
        assert(w.scanResults().empty() && d.scanStops == 1);
        assert(d.scanPolls == 1); // somente a consulta inicial ocorreu; resultado tardio não foi aceito
    }
    {
        // Timeout normal quando o scan continua em execução.
        FakeDriver d;
        WifiManager w(d, "AP", "12345678");
        assert(w.scan() == Result::Ok);
        w.connect(net);
        w.tick(100);
        assert(d.staStarts == 0);
        w.tick(10100);
        assert(w.scanStatus() == ScanStatus::Failed && d.scanStops == 1);
        assert(d.staStarts == 1); // a conexão não fica bloqueada pelo scan que expirou
        assert(w.scan() == Result::Busy); // conectando
    }
    {
        // Persistência (#10): só credenciais que conectaram são entregues para gravar,
        // uma única vez; configuração lida da NVS não é regravada; forget() volta ao AP.
        FakeDriver d;
        WifiManager w(d, "AP", "12345678");
        NetworkConfig toSave;
        assert(w.connect(net) == Result::Ok);
        w.tick(0);
        assert(!w.takeConfigToPersist(toSave));  // ainda conectando
        d.status = LinkStatus::AuthFailed;
        w.tick(10);
        assert(!w.takeConfigToPersist(toSave));  // senha errada não é persistida
        w.tick(6000);  // nova tentativa após o recuo
        d.status = LinkStatus::Connected;
        w.tick(6010);
        assert(w.state() == StaState::Connected);
        assert(w.takeConfigToPersist(toSave) && toSave.ssid == "casa" && toSave.password == "senha-correta");
        assert(!w.takeConfigToPersist(toSave));
        d.status = LinkStatus::Pending;
        w.tick(7000);  // perda e reconexão não pedem nova gravação
        w.tick(20000);
        d.status = LinkStatus::Connected;
        w.tick(20010);
        assert(w.state() == StaState::Connected);
        assert(!w.takeConfigToPersist(toSave));

        FakeDriver d2;
        WifiManager boot(d2, "AP", "12345678");
        assert(boot.connect(net, true) == Result::Ok);
        boot.tick(0);
        d2.status = LinkStatus::Connected;
        boot.tick(1);
        assert(boot.state() == StaState::Connected && !boot.takeConfigToPersist(toSave));
        boot.forget();
        assert(boot.state() == StaState::Idle && boot.lastError() == WifiError::None);
        boot.tick(100);
        assert(d2.staStarts == 1);  // nenhuma nova tentativa após o reset de rede
    }
    std::puts("WifiManager: OK");
}

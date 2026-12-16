#include <cassert>
#include <cstdio>
#include "coffee/network/WifiManager.h"
using namespace coffee;

struct FakeDriver : WifiDriver {
    LinkStatus status = LinkStatus::Pending;
    ScanStatus scanning = ScanStatus::Running;
    int apStarts = 0, staStarts = 0, scanStops = 0;
    bool startAp(const std::string&, const std::string&) override { ++apStarts; return true; }
    bool startSta(const NetworkConfig&) override { ++staStarts; status = LinkStatus::Pending; return true; }
    void stopSta() override { status = LinkStatus::Pending; }
    LinkStatus link() override { return status; }
    bool startScan() override { return true; }
    ScanStatus pollScan(std::vector<ScanNetwork>&) override { return scanning; }
    void stopScan() override { ++scanStops; }
};

int main() {
    const NetworkConfig net{"casa", "senha-correta"};
    {   // AP exige senha
        FakeDriver d;
        WifiManager open(d, "AP", ""), shortPw(d, "AP", "1234567"), ok(d, "AP", "12345678");
        assert(open.begin() == Result::Invalid && shortPw.begin() == Result::Invalid && d.apStarts == 0);
        assert(ok.begin() == Result::Ok && ok.apActive() && d.apStarts == 1);
        assert(ok.connect({"", ""}) == Result::Invalid);
        assert(ok.connect({"casa", "curta"}) == Result::Invalid);
    }
    {   // timeout e recuo exponencial limitado
        FakeDriver d; WifiManager w(d, "AP", "12345678");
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
    {   // senha errada, rede ausente, queda e reconexão com overflow do relógio
        FakeDriver d; WifiManager w(d, "AP", "12345678");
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
    {   // scan assíncrono adia a conexão e expira
        FakeDriver d; WifiManager w(d, "AP", "12345678");
        assert(w.scan() == Result::Ok && w.scan() == Result::Busy);
        w.connect(net);
        w.tick(100); assert(d.staStarts == 0);
        w.tick(10100);
        assert(w.scanStatus() == ScanStatus::Failed && d.scanStops == 1 && d.staStarts == 1);
        assert(w.scan() == Result::Busy);  // conectando
    }
    std::puts("WifiManager: OK");
}

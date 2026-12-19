// Testes de domínio sem ESP32: JSON, NVS (#10), receitas (#15/#16), sensores
// (#19/#20), atuadores (#21), segurança (#22), controle (#27/#28) e interface local (#14).
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include "coffee/config/BoardConfig.h"
#include "coffee/control/FlowController.h"
#include "coffee/control/SafetyController.h"
#include "coffee/control/TemperatureController.h"
#include "coffee/drivers/Actuators.h"
#include "coffee/drivers/Sensors.h"
#include "coffee/services/ConfigStore.h"
#include "coffee/services/RecipeManager.h"
#include "coffee/ui/LocalInterface.h"
#include "coffee/util/Json.h"
#include "sim/Doubles.h"
#include "sim/Fixtures.h"

#define CHECK(cond)                                                               \
    do {                                                                          \
        if (!(cond)) {                                                            \
            std::fprintf(stderr, "%s:%d: CHECK falhou: %s\n", __FILE__, __LINE__, #cond); \
            std::exit(1);                                                         \
        }                                                                         \
    } while (0)

using namespace coffee;
using namespace coffee::sim;

namespace {

void testJson() {
    JsonValue v;
    CHECK(parseJson("{\"a\":[1,2.5,-3e2],\"b\":\"x\\u00e9\",\"c\":null,\"d\":true}", v));
    CHECK(v.find("a")->items.size() == 3 && v.find("a")->items[2].number == -300);
    CHECK(v.find("b")->string == "x\xc3\xa9");
    const char* invalid[] = {"", "{", "{\"a\":1,}", "{\"a\":1,\"a\":2}", "[01]", "[1.]", "[NaN]", "[1e999]",
                             "{\"a\":1} x", "\"\\ud800\"", "[\"\xc0\xaf\"]", "[[[[[1]]]]]", "{'a':1}"};
    for (std::size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i) CHECK(!parseJson(invalid[i], v));
    JsonLimits small;
    small.maxStringBytes = 4;
    CHECK(!parseJson("\"abcde\"", v, small));
    CHECK(jsonNumber(std::numeric_limits<double>::quiet_NaN()) == "null");
    CHECK(jsonNumber(std::numeric_limits<double>::infinity()) == "null");
    CHECK(jsonNumber(93.5) == "93.5");
    CHECK(jsonEscape(std::string("a\"\x01") + static_cast<char>(0xff)) == "a\\\"\\u0001\\u00ff");
    CHECK(crc32("123456789") == 0xcbf43926u);
}

void testConfigStore() {
    MemoryNvs nvs;
    ConfigStore store(nvs);
    NetworkConfig out;
    // Boot limpo.
    CHECK(store.load(out) == Result::NotFound && out.ssid.empty());
    // Validação antes de gravar.
    CHECK(store.save(NetworkConfig{"", "12345678"}) == Result::Invalid);
    CHECK(store.save(NetworkConfig{"casa", "curta"}) == Result::Invalid);
    CHECK(nvs.values.empty());
    // Save/load (persistência após "reset": novo ConfigStore sobre a mesma NVS).
    CHECK(store.save(NetworkConfig{"casa", "senha-secreta"}) == Result::Ok);
    ConfigStore afterReboot(nvs);
    CHECK(afterReboot.load(out) == Result::Ok && out.ssid == "casa" && out.password == "senha-secreta");
    // Rede aberta.
    CHECK(store.save(NetworkConfig{"aberta", ""}) == Result::Ok);
    CHECK(store.load(out) == Result::Ok && out.ssid == "aberta" && out.password.empty());
    // Corrupção: CRC divergente => erro explícito, nunca configuração parcial.
    nvs.values["pass"] = "adulterada";
    CHECK(store.load(out) == Result::Failed && out.ssid.empty() && out.password.empty());
    // Versão desconhecida.
    CHECK(store.save(NetworkConfig{"casa", "senha-secreta"}) == Result::Ok);
    nvs.values["ver"] = "9";
    CHECK(store.load(out) == Result::Failed);
    // Gravação interrompida em cada ponto: nunca é lida como válida.
    for (int cut = 0; cut < 5; ++cut) {
        MemoryNvs partial;
        ConfigStore s(partial);
        CHECK(s.save(NetworkConfig{"antiga", "senha-antiga"}) == Result::Ok);
        partial.writes = 0;
        partial.failAfterWrites = cut;
        CHECK(s.save(NetworkConfig{"nova", "senha-nova!"}) == Result::Failed);
        partial.failAfterWrites = -1;
        NetworkConfig loaded;
        const Result r = s.load(loaded);
        CHECK(r == Result::Failed || (r == Result::Ok && loaded.ssid == "antiga"));
    }
    // NVS indisponível.
    nvs.unavailable = true;
    CHECK(store.load(out) == Result::Failed);
    CHECK(store.save(NetworkConfig{"casa", "senha-secreta"}) == Result::Failed);
    nvs.unavailable = false;
    // Reset apaga somente as chaves de rede.
    nvs.values["outro-modulo"] = "preservado";
    CHECK(store.save(NetworkConfig{"casa", "senha-secreta"}) == Result::Ok);
    CHECK(store.resetNetwork() == Result::Ok);
    CHECK(store.load(out) == Result::NotFound);
    CHECK(nvs.values.size() == 1 && nvs.values["outro-modulo"] == "preservado");
    // Rede inicial de Secrets.h: uma única vez; o reset físico não a reativa.
    CHECK(!store.initialNetworkUsed());
    CHECK(store.markInitialNetworkUsed() == Result::Ok && store.initialNetworkUsed());
    CHECK(store.save(NetworkConfig{"casa", "senha-secreta"}) == Result::Ok);
    CHECK(store.resetNetwork() == Result::Ok);
    CHECK(store.initialNetworkUsed() && store.load(out) == Result::NotFound);
    nvs.unavailable = true;
    CHECK(store.initialNetworkUsed());  // falha de leitura: não reconecta sozinho
    nvs.unavailable = false;
}

void testRecipeValidation() {
    const RecipeLimits limits = testLimits();
    ValidationError error;
    Recipe r = testRecipe(1);
    CHECK(validateRecipe(r, limits, &error) == Result::Ok);
    r = testRecipe(5);
    CHECK(validateRecipe(r, limits, &error) == Result::Ok);
    r.stageCount = 0;
    CHECK(validateRecipe(r, limits, &error) == Result::Invalid && error.field == "stages" &&
          std::string(error.reason) == "count");
    r.stageCount = 6;
    CHECK(validateRecipe(r, limits, &error) == Result::Invalid && std::string(error.reason) == "count");
    // Limites não configurados impedem aceite.
    CHECK(validateRecipe(testRecipe(), RecipeLimits(), &error) == Result::Invalid && error.field == "limits");
    RecipeLimits incoherent = limits;
    incoherent.minFlowMlS = 20;
    CHECK(validateRecipe(testRecipe(), incoherent, &error) == Result::Invalid &&
          std::string(error.reason) == "invalid_limits");
    // Fronteiras e valores não finitos com campo identificável.
    r = testRecipe(3);
    r.stages[2].flowMlS = std::numeric_limits<float>::quiet_NaN();
    CHECK(validateRecipe(r, limits, &error) == Result::Invalid && error.field == "stages[2].flow_ml_s" &&
          std::string(error.reason) == "not_finite");
    r = testRecipe(3);
    r.temperatureC = std::numeric_limits<float>::infinity();
    CHECK(validateRecipe(r, limits, &error) == Result::Invalid && error.field == "temperature_c");
    r = testRecipe(3);
    r.temperatureC = limits.maxTemperatureC;
    CHECK(validateRecipe(r, limits) == Result::Ok);
    r.temperatureC = limits.maxTemperatureC + 0.1f;
    CHECK(validateRecipe(r, limits, &error) == Result::Invalid && std::string(error.reason) == "range");
    r = testRecipe(3);
    r.stages[1].waitS = -1;
    CHECK(validateRecipe(r, limits, &error) == Result::Invalid && error.field == "stages[1].wait_s");
    r = testRecipe(3);
    r.stages[0].volumeMl = 300; r.stages[1].volumeMl = 300; r.stages[2].volumeMl = 10;
    CHECK(validateRecipe(r, limits, &error) == Result::Invalid && std::string(error.reason) == "total_volume");
    // Strings.
    r = testRecipe(1);
    r.id = std::string(kMaxRecipeIdBytes + 1, 'a');
    CHECK(validateRecipe(r, limits, &error) == Result::Invalid && error.field == "id" &&
          std::string(error.reason) == "length");
    r.id = "Maiuscula";
    CHECK(validateRecipe(r, limits, &error) == Result::Invalid && std::string(error.reason) == "format");
    r.id = "-x";
    CHECK(validateRecipe(r, limits, &error) == Result::Invalid);
    r.id = "ok";
    r.name = std::string(kMaxRecipeNameBytes + 1, 'n');
    CHECK(validateRecipe(r, limits, &error) == Result::Invalid && error.field == "name");
    r.name = "tab\tinvalido";
    CHECK(validateRecipe(r, limits, &error) == Result::Invalid && std::string(error.reason) == "format");
    r.name = "";
    CHECK(validateRecipe(r, limits, &error) == Result::Invalid && std::string(error.reason) == "required");

    // JSON estrutural: quantidade consistente com array e campos obrigatórios.
    JsonValue v;
    Recipe parsed;
    CHECK(parseJson(recipeToJson(testRecipe(5)), v, recipeJsonLimits()));
    CHECK(recipeFromJson(v, parsed, error) == Result::Ok && parsed.stageCount == 5 &&
          parsed.stages[4].volumeMl == testRecipe(5).stages[4].volumeMl);
    CHECK(parseJson("{\"id\":\"a\",\"name\":\"b\",\"temperature_c\":90,\"stage_count\":2,"
                    "\"stages\":[{\"volume_ml\":10,\"flow_ml_s\":2,\"wait_s\":0}]}", v));
    CHECK(recipeFromJson(v, parsed, error) == Result::Invalid && error.field == "stage_count");
    CHECK(parseJson("{\"id\":\"a\",\"name\":\"b\",\"temperature_c\":90,\"stages\":[{\"volume_ml\":10,\"wait_s\":0}]}", v));
    CHECK(recipeFromJson(v, parsed, error) == Result::Invalid && error.field == "stages[0].flow_ml_s" &&
          std::string(error.reason) == "required");
    CHECK(parseJson("{\"id\":\"a\",\"name\":\"b\",\"temperature_c\":\"90\",\"stages\":[]}", v));
    CHECK(recipeFromJson(v, parsed, error) == Result::Invalid && error.field == "temperature_c");
    CHECK(parseJson("{\"id\":\"a\",\"name\":\"b\",\"temperature_c\":90,\"stages\":[],\"x\":1}", v));
    CHECK(recipeFromJson(v, parsed, error) == Result::Invalid && std::string(error.reason) == "unknown_field");
    CHECK(parseJson("{\"id\":\"a\",\"name\":\"b\",\"temperature_c\":90,\"stages\":[]}", v));
    CHECK(recipeFromJson(v, parsed, error) == Result::Invalid && error.field == "stages");
    CHECK(parseJson("{\"id\":\"a\",\"name\":\"b\",\"temperature_c\":1e300,\"stages\":[{\"volume_ml\":10,\"flow_ml_s\":2,\"wait_s\":0}]}", v));
    CHECK(recipeFromJson(v, parsed, error) == Result::Invalid && std::string(error.reason) == "not_finite");
}

struct FakeUsage : RecipeUsage {
    std::string id;
    bool recipeInUse(const std::string& candidate) const override { return candidate == id; }
};

void testRecipeCatalog() {
    MemoryFs fs;
    RecipeManager catalog(fs, testLimits());
    CHECK(catalog.begin() == Result::Ok && catalog.loadStatus() == RecipeManager::LoadStatus::Empty);
    Recipe a = testRecipe(2);
    a.id = "a";
    Recipe b = testRecipe(5);
    b.id = "b";
    CHECK(catalog.create(a) == Result::Ok);
    CHECK(catalog.create(a) == Result::Conflict);  // id único
    CHECK(catalog.create(b) == Result::Ok);
    Recipe invalid = testRecipe(1);
    invalid.id = "c";
    invalid.stages[0].flowMlS = 0;
    ValidationError error;
    CHECK(catalog.create(invalid, &error) == Result::Invalid && error.field == "stages[0].flow_ml_s");
    CHECK(catalog.size() == 2);
    CHECK(catalog.select("b") == Result::Ok);
    CHECK(catalog.select("zz") == Result::NotFound);

    // Persistência após reboot.
    RecipeManager rebooted(fs, testLimits());
    CHECK(rebooted.begin() == Result::Ok && rebooted.loadStatus() == RecipeManager::LoadStatus::Loaded);
    Recipe loaded;
    std::string selected;
    CHECK(rebooted.size() == 2 && rebooted.load("b", loaded) == Result::Ok && loaded.stageCount == 5);
    CHECK(rebooted.selected(selected) == Result::Ok && selected == "b");
    std::string ids[1];
    std::size_t count = 0;
    CHECK(rebooted.list(ids, 1, count) == Result::NoSpace && count == 1);

    // Edição e exclusão; receita em uso protegida.
    FakeUsage usage;
    usage.id = "b";
    rebooted.setUsage(&usage);
    loaded.name = "Editada";
    CHECK(rebooted.update(loaded) == Result::Conflict);
    CHECK(rebooted.remove("b") == Result::Conflict);
    usage.id.clear();
    CHECK(rebooted.update(loaded) == Result::Ok);
    Recipe missing = testRecipe(1);
    missing.id = "naoexiste";
    CHECK(rebooted.update(missing) == Result::NotFound);
    CHECK(rebooted.remove("b") == Result::Ok);
    CHECK(rebooted.selected(selected) == Result::NotFound);  // seleção removida junto
    CHECK(rebooted.remove("b") == Result::NotFound);

    // Escrita interrompida: arquivo principal preservado e memória inalterada.
    fs.truncateNextWrite = true;
    Recipe c = testRecipe(1);
    c.id = "c";
    CHECK(rebooted.create(c) == Result::Failed && rebooted.size() == 1);
    RecipeManager afterCrash(fs, testLimits());
    CHECK(afterCrash.begin() == Result::Ok && afterCrash.size() == 1);

    // Queda de energia entre renomeações: recuperação pelo temporário.
    for (int cut = 0; cut < 6; ++cut) {
        MemoryFs power;
        RecipeManager m(power, testLimits());
        CHECK(m.begin() == Result::Ok && m.create(a) == Result::Ok);
        power.ops = 0;
        power.failAfterOps = cut;
        const Result r = m.create(b);
        power.failAfterOps = -1;
        RecipeManager recovered(power, testLimits());
        CHECK(recovered.begin() == Result::Ok);
        Recipe tmp;
        CHECK(recovered.load("a", tmp) == Result::Ok);  // nunca perde o que já foi confirmado
        if (r == Result::Ok) CHECK(recovered.load("b", tmp) == Result::Ok);
    }

    // Corrupção do principal: usa backup; corrupção total: erro explícito.
    std::string file = fs.files[RecipeManager::kPath];
    fs.files[RecipeManager::kPath][file.size() - 3] ^= 0x01;
    RecipeManager fromBackup(fs, testLimits());
    CHECK(fromBackup.begin() == Result::Ok && fromBackup.loadStatus() == RecipeManager::LoadStatus::Recovered);
    fs.files[RecipeManager::kPath] = "lixo";
    fs.files[RecipeManager::kBackupPath] = "coffee-recipes v1 00000000\n{}";
    fs.files.erase(RecipeManager::kTempPath);
    RecipeManager corrupt(fs, testLimits());
    CHECK(corrupt.begin() == Result::Failed && corrupt.loadStatus() == RecipeManager::LoadStatus::Corrupt &&
          corrupt.size() == 0);
    CHECK(corrupt.create(a) == Result::Ok);  // nova gravação substitui a corrompida

    // Capacidade.
    MemoryFs full;
    RecipeManager many(full, testLimits());
    CHECK(many.begin() == Result::Ok);
    for (std::size_t i = 0; i < kMaxRecipes; ++i) {
        Recipe r = testRecipe(1);
        r.id = "r" + std::to_string(i);
        CHECK(many.create(r) == Result::Ok);
    }
    Recipe extra = testRecipe(1);
    extra.id = "extra";
    CHECK(many.create(extra) == Result::NoSpace);
    RecipeManager manyReloaded(full, testLimits());
    CHECK(manyReloaded.begin() == Result::Ok && manyReloaded.size() == kMaxRecipes);
}

struct FakeProbe : TemperatureProbe {
    bool ok = true;
    float c = 25;
    int ageMs = 0;
    bool sample(uint32_t nowMs, float& celsius, uint32_t& at) override {
        celsius = c;
        at = nowMs - static_cast<uint32_t>(ageMs);
        return ok;
    }
};

struct FakePulses : PulseSource {
    uint32_t n = 0;
    uint32_t count() override { return n; }
};

struct FakeInput : DigitalInput {
    bool level = false;
    bool read() override { return level; }
};

struct FakeOutput : DigitalOutput {
    bool level = false;
    int writes = 0;
    void write(bool l) override { level = l; ++writes; }
};

void testSensors() {
    FakeProbe probe;
    TemperatureChannelConfig config;
    config.maxAgeMs = 1000;
    config.rejectSentinels = true;
    TemperatureChannel channel(probe, config);
    CHECK(channel.update(100).valid && channel.reading().celsius == 25 && channel.reading().acquiredAtMs == 100);
    // Falha isolada mantém a última leitura boa (com timestamp original) até ficar obsoleta.
    probe.ok = false;
    CHECK(channel.update(600).valid && channel.reading().acquiredAtMs == 100);
    CHECK(!channel.update(1200).valid && channel.reading().diagnostic == TemperatureDiagnostic::Disconnected);
    CHECK(channel.reading().celsius == 0);  // inválida, mas marcada como tal; nunca "0 °C válido"
    probe.ok = true;
    probe.c = -127;  // sentinela de sensor desconectado
    CHECK(!channel.update(5000).valid && channel.reading().diagnostic == TemperatureDiagnostic::OutOfRange);
    probe.c = 30;
    probe.ageMs = 2000;
    CHECK(!channel.update(9000).valid && channel.reading().diagnostic == TemperatureDiagnostic::Stale);
    probe.ageMs = 0;
    CHECK(channel.update(9100).valid);
    probe.c = 80;  // 50 °C em 100 ms
    CHECK(channel.update(9200).diagnostic == TemperatureDiagnostic::Implausible);
    // Salto persistente: fica inválido após a janela de validade e então reaprende a referência.
    CHECK(!channel.update(10500).valid);
    CHECK(channel.update(10600).diagnostic == TemperatureDiagnostic::Ok && channel.reading().celsius == 80);
    // Overflow do relógio na aquisição.
    FakeProbe probe2;
    TemperatureChannel wrap(probe2, config);
    CHECK(wrap.update(0xfffffff0u).valid && wrap.update(0x10u).valid);

    // Vazão: sem calibração é inválida; com calibração converte pulsos.
    FakePulses pulses;
    FlowSensorCalibration cal;
    FlowChannel uncalibrated(pulses, cal);
    uncalibrated.update(0);
    CHECK(!uncalibrated.valid());
    cal.configured = true;
    cal.pulsesPerMl = 2;
    cal.maxPlausibleFlowMlS = 50;
    cal.windowMs = 500;
    FlowChannel flow(pulses, cal);
    flow.update(0);
    pulses.n = 10;
    flow.update(250);
    CHECK(!flow.valid() && flow.volumeMl() == 5);  // janela incompleta
    pulses.n = 20;
    flow.update(500);
    CHECK(flow.valid() && std::fabs(flow.flowMlS() - 20) < 1e-3f && flow.volumeMl() == 10);
    flow.update(1000);
    CHECK(flow.valid() && flow.flowMlS() == 0);  // zero fluxo
    pulses.n = 20 + 1000;  // ruído: 1000 pulsos em 500 ms
    flow.update(1500);
    CHECK(!flow.valid() && flow.noiseDetected());
    // Volta do contador de 32 bits.
    FakePulses wrapPulses;
    wrapPulses.n = 0xfffffffeu;
    FlowChannel wrapFlow(wrapPulses, cal);
    wrapFlow.update(0);
    wrapPulses.n = 2;
    wrapFlow.update(500);
    CHECK(wrapFlow.volumeMl() == 2);

    // Nível de água com debounce e polaridade.
    FakeInput level;
    WaterLevelChannel water(level, false, 200);  // nível baixo = água presente
    level.level = false;
    water.update(0);
    CHECK(!water.valid());
    water.update(250);
    CHECK(water.valid() && water.present());
    level.level = true;  // reservatório vazio
    water.update(300);
    CHECK(water.present());  // ainda filtrando
    water.update(520);
    CHECK(!water.present());

    HardwareSensors hw(channel, flow, water);
    const SensorSnapshot s = hw.read(20000);
    CHECK(!s.valid || s.sampledAtMs <= 20000);
}

void testActuators() {
    FakeOutput heaterPin, pumpPin;
    ActuatorConfig config;
    config.heaterActiveHigh = false;  // driver ativo em nível baixo
    config.maxHeaterDuty = 0.8f;
    config.heaterWindowMs = 1000;
    config.heaterMinOnMs = 0;
    GpioActuators act(heaterPin, pumpPin, config);
    act.begin();
    CHECK(heaterPin.level == true && pumpPin.level == false);  // nível inativo no boot
    // Habilitação prematura recusada; zero é sempre aceito.
    CHECK(act.setHeater(0.5f) == Result::Unsafe && act.setHeater(0) == Result::Ok);
    CHECK(act.arm() == Result::Ok);
    CHECK(act.setHeater(std::numeric_limits<float>::quiet_NaN()) == Result::Invalid);
    CHECK(act.setHeater(-0.1f) == Result::Invalid && act.setHeater(1.1f) == Result::Invalid);
    CHECK(act.setHeater(1.0f) == Result::Ok && std::fabs(act.heaterDuty() - 0.8f) < 1e-6f);  // limitado
    act.tick(0);
    CHECK(heaterPin.level == false);  // ativo
    act.tick(799);
    CHECK(heaterPin.level == false);
    act.tick(800);
    CHECK(heaterPin.level == true);   // fim do tempo ligado na janela
    act.tick(1000);
    CHECK(heaterPin.level == false);  // nova janela
    // allOff prevalece e desarma.
    CHECK(act.setPump(0.5f) == Result::Ok);
    act.allOff();
    CHECK(heaterPin.level == true && pumpPin.level == false && !act.armed());
    act.tick(1100);
    CHECK(heaterPin.level == true);
    CHECK(act.setPump(0.5f) == Result::Unsafe);

    TimeProportionalOutput out(100, 10);
    out.setDuty(0.05f);  // 5 ms < mínimo => não liga
    CHECK(!out.active(0) && !out.active(4));
    out.setDuty(0.5f);
    CHECK(out.active(100) && !out.active(150));
    out.setDuty(1.0f);
    CHECK(out.active(0xfffffff0u) && out.active(0x40u));  // overflow do relógio
}

SensorSnapshot goodSample(uint32_t now, float c = 60) {
    SensorSnapshot s;
    s.valid = s.temperatureValid = s.flowValid = s.waterValid = s.waterPresent = true;
    s.temperatureC = c;
    s.sampledAtMs = now;
    return s;
}

struct CountingActuators : Actuators {
    int offs = 0;
    Result setHeater(float) override { return Result::Ok; }
    Result setPump(float) override { return Result::Ok; }
    void allOff() override { ++offs; }
};

void testSafetySupervisor() {
    SafetyController unconfigured;
    CHECK(unconfigured.evaluate(goodSample(0), 0) == Result::Unsafe);
    CHECK(unconfigured.check(goodSample(0), 0) == Fault::LimitsNotConfigured);

    SafetyController safety(testSafety());
    CHECK(safety.evaluate(goodSample(100), 100, true) == Result::Ok);
    SensorSnapshot s = goodSample(100);
    s.waterPresent = false;
    CHECK(safety.check(s, 100) == Fault::NoWater);
    s = goodSample(100);
    s.temperatureValid = false;
    CHECK(safety.check(s, 100) == Fault::Sensor);
    CHECK(safety.check(goodSample(100, 98), 100) == Fault::OverTemperature);
    CHECK(safety.check(goodSample(100), 1700) == Fault::Sensor);           // amostra obsoleta
    CHECK(safety.check(goodSample(0xffffff00u), 0x100u) == Fault::None);    // overflow (512 ms)
    // Em repouso não retém; durante preparo retém a primeira causa.
    s = goodSample(200);
    s.waterPresent = false;
    CHECK(safety.evaluate(s, 200, false) == Result::Unsafe && !safety.tripped());
    CHECK(safety.evaluate(s, 200, true) == Result::Unsafe && safety.fault() == Fault::NoWater);
    CHECK(safety.evaluate(goodSample(300, 99), 300, true) == Result::Unsafe && safety.fault() == Fault::NoWater);
    CountingActuators act;
    CHECK(safety.enforce(act) && act.offs == 1);
    // Reconhecimento com causa ainda presente é recusado.
    CHECK(safety.acknowledge(s, 300) == Result::Unsafe && safety.tripped());
    CHECK(safety.evaluate(goodSample(400), 400, true) == Result::Unsafe);  // continua retida
    CHECK(safety.acknowledge(goodSample(500), 500) == Result::Ok && !safety.tripped());
    safety.trip(Fault::Timeout);
    CHECK(safety.fault() == Fault::Timeout);
    safety.trip(Fault::Actuator);
    CHECK(safety.fault() == Fault::Timeout);  // primeira causa preservada
}

void testTemperatureControl() {
    float duty = 1;
    TemperatureController none;
    CHECK(none.update(90, goodSample(0), 0, duty) == Result::NotImplemented && duty == 0);
    TemperatureController pi(testThermal());
    // Degrau grande: saturação sem acumular integral (anti-windup).
    for (uint32_t t = 0; t < 60000; t += 100) {
        CHECK(pi.update(90, goodSample(t, 25), t, duty) == Result::Ok && duty == 1);
    }
    CHECK(pi.integral() < 0.05f);
    // Próximo da referência: saída proporcional pequena.
    CHECK(pi.update(90, goodSample(60000, 89.5f), 60000, duty) == Result::Ok && duty > 0 && duty < 0.2f);
    // Acima da referência + corte: zero.
    CHECK(pi.update(90, goodSample(60100, 91.5f), 60100, duty) == Result::Ok && duty == 0);
    // Falha de sensor => zero e Failed.
    SensorSnapshot bad = goodSample(60200);
    bad.temperatureValid = false;
    CHECK(pi.update(90, bad, 60200, duty) == Result::Failed && duty == 0);
    CHECK(pi.update(std::numeric_limits<float>::quiet_NaN(), goodSample(60300), 60300, duty) == Result::Failed);
    // Intervalo anormal não integra.
    pi.reset();
    pi.update(90, goodSample(0, 89), 0, duty);
    const float before = pi.integral();
    pi.update(90, goodSample(100000, 89), 100000, duty);
    CHECK(pi.integral() == before);
}

void testFlowControl() {
    float duty = 1;
    Stage stage;
    stage.volumeMl = 20;
    stage.flowMlS = 4;
    FlowController none;
    CHECK(none.update(stage, goodSample(0), 0, duty) == Result::NotImplemented && duty == 0);

    FlowController flow(testFlow());
    SensorSnapshot s = goodSample(0);
    s.volumeMl = 100;  // volume acumulado de etapas anteriores
    CHECK(flow.update(stage, s, 0, duty) == Result::Ok && duty >= 0.4f && duty <= 0.6f);  // feedforward + P
    s.volumeMl = 110;
    s.flowMlS = 4;
    CHECK(flow.update(stage, s, 2500, duty) == Result::Ok && !flow.done() && flow.stageVolumeMl() == 10);
    s.volumeMl = 119.6f;
    CHECK(flow.update(stage, s, 5000, duty) == Result::Ok && flow.done() && duty == 0);
    // reset separa etapas.
    flow.reset();
    s.volumeMl = 119.6f;
    CHECK(flow.update(stage, s, 5100, duty) == Result::Ok && !flow.done() && flow.stageVolumeMl() == 0);
    // Estagnação: bomba acionada sem progresso.
    CHECK(flow.update(stage, s, 7200, duty) == Result::Failed && flow.fault() == Fault::NoFlow && duty == 0);
    // Timeout com progresso lento contínuo.
    FlowTuning slow = testFlow();
    slow.stallTimeoutMs = 100000;
    FlowController timed(slow);
    s.volumeMl = 0;
    CHECK(timed.update(stage, s, 0, duty) == Result::Ok);
    s.volumeMl = 5;
    CHECK(timed.update(stage, s, 15100, duty) == Result::Failed && timed.fault() == Fault::Timeout);
    // Sensor de vazão inválido.
    FlowController sensorFail(testFlow());
    s.flowValid = false;
    CHECK(sensorFail.update(stage, s, 0, duty) == Result::Failed && sensorFail.fault() == Fault::Sensor);
}

void testLocalInterface() {
    FakeInput button;
    FakeOutput led;
    LocalInterfaceConfig config;
    config.debounceMs = 50;
    config.longPressMs = 5000;
    config.pressedLevel = false;
    LocalInterface ui(&button, &led, config);
    CHECK(LocalInterface().begin() == Result::NotImplemented);
    CHECK(ui.begin() == Result::Ok);
    button.level = true;  // solto
    uint32_t t = 0xffffff00u;  // atravessa o overflow de millis
    for (int i = 0; i < 10; ++i, t += 10) CHECK(ui.tick(t) == ButtonEvent::None);
    // Bounce: alternâncias rápidas não geram evento.
    for (int i = 0; i < 10; ++i, t += 5) {
        button.level = (i % 2) != 0;
        CHECK(ui.tick(t) == ButtonEvent::None);
    }
    button.level = true;
    for (int i = 0; i < 10; ++i, t += 10) CHECK(ui.tick(t) == ButtonEvent::None);
    // Pressão curta.
    button.level = false;
    int shorts = 0, longs = 0;
    for (int i = 0; i < 50; ++i, t += 10) {
        const ButtonEvent e = ui.tick(t);
        shorts += e == ButtonEvent::ShortPress;
        longs += e == ButtonEvent::LongPress;
    }
    button.level = true;
    for (int i = 0; i < 20; ++i, t += 10) {
        const ButtonEvent e = ui.tick(t);
        shorts += e == ButtonEvent::ShortPress;
        longs += e == ButtonEvent::LongPress;
    }
    CHECK(shorts == 1 && longs == 0);
    // Pressão longa: um único evento, sem pressão curta ao soltar.
    button.level = false;
    shorts = longs = 0;
    for (int i = 0; i < 700; ++i, t += 10) {
        const ButtonEvent e = ui.tick(t);
        shorts += e == ButtonEvent::ShortPress;
        longs += e == ButtonEvent::LongPress;
    }
    button.level = true;
    for (int i = 0; i < 20; ++i, t += 10) {
        const ButtonEvent e = ui.tick(t);
        shorts += e == ButtonEvent::ShortPress;
        longs += e == ButtonEvent::LongPress;
    }
    CHECK(shorts == 0 && longs == 1);

    // Botão preso no boot não reseta a rede.
    FakeInput stuck;
    stuck.level = false;
    LocalInterface ui2(&stuck, nullptr, config);
    CHECK(ui2.begin() == Result::Ok);
    for (uint32_t ms = 0; ms < 10000; ms += 10) CHECK(ui2.tick(ms) == ButtonEvent::None);

    // Indicação.
    CHECK(indicationFor(BrewState::Error, StaState::Connected) == IndicatorPattern::FastBlink);
    CHECK(indicationFor(BrewState::Heating, StaState::Idle) == IndicatorPattern::Solid);
    CHECK(indicationFor(BrewState::Idle, StaState::Waiting) == IndicatorPattern::SlowBlink);
    CHECK(indicationFor(BrewState::Idle, StaState::Connected) == IndicatorPattern::Off);
    ui.setIndication(IndicatorPattern::Solid);
    ui.tick(t);
    CHECK(led.level == true);

    LoopMonitor monitor;
    monitor.record(0xfffffff0u);
    monitor.record(0x10u);
    monitor.record(0x30u);
    CHECK(monitor.maxGapUs() == 0x20u && monitor.meanGapUs() == 0x20u);
}

struct FakePwm : PwmChannel {
    float duty = -1;
    void setDuty(float d) override { duty = d; }
};

struct FakeDuty : PumpDutySource {
    float duty = 0;
    float appliedPumpDuty() const override { return duty; }
};

// Protótipo sem sensores de nível/vazão (bancada com DS18B20 + bomba PWM).
void testPrototypeWithoutWaterAndFlowSensors() {
    // Modelo da bomba a partir de 300 mL em 44,47 s (50 %) e 40,295 s (80 %).
    PumpFlowModel model;
    model.configured = true;
    model.minDuty = 0.4f;
    model.interceptMlS = 5.5812f;
    model.fullDutyMlS = 7.9111f;
    CHECK(model.flowAt(0.3f) == 0);
    CHECK(std::fabs(model.flowAt(0.5f) - 300.0f / 44.47f) < 0.01f);
    CHECK(std::fabs(model.flowAt(0.8f) - 300.0f / 40.295f) < 0.01f);

    FakeDuty pump;
    EstimatedFlowChannel flow(pump, model);
    flow.update(0);
    pump.duty = 0.5f;
    flow.update(0);  // muda o duty no instante 0
    for (uint32_t t = 100; t <= 44470; t += 100) flow.update(t);
    CHECK(std::fabs(flow.volumeMl() - 300.0f) < 1.0f);  // reproduz o ensaio
    pump.duty = 0;
    flow.update(44570);
    flow.update(50000);
    CHECK(flow.flowMlS() == 0 && flow.volumeMl() < 301.5f);

    FakeProbe probe;
    TemperatureChannel temperature(probe);
    EstimatedSensors sensors(temperature, flow);
    const SensorSnapshot s = sensors.read(60000);
    CHECK(s.valid && s.flowEstimated && !s.waterValid && s.temperatureValid);

    // Sem sensor de nível o supervisor só libera com a dispensa explícita.
    SafetyController strict(testSafety());
    CHECK(strict.check(s, 60000) == Fault::Sensor);
    SafetyLimits relaxed = testSafety();
    relaxed.requireWaterSensor = false;
    SafetyController bench(relaxed);
    CHECK(bench.check(s, 60000) == Fault::None);
    CHECK(bench.check(goodSample(60000, 99), 60000) == Fault::OverTemperature);

    // Feedforward pelo inverso do modelo (intercepto != 0).
    FlowTuning tuning = testFlow();
    tuning.flowInterceptMlS = model.interceptMlS;
    tuning.flowAtFullDutyMlS = model.fullDutyMlS;
    tuning.kp = 0;
    tuning.ki = 0;
    tuning.minDuty = 0.4f;
    FlowController controller(tuning);
    Stage stage;
    stage.volumeMl = 50;
    stage.flowMlS = 300.0f / 40.295f;
    float duty = 0;
    SensorSnapshot sample = goodSample(0);
    CHECK(controller.update(stage, sample, 0, duty) == Result::Ok && std::fabs(duty - 0.8f) < 0.01f);
    stage.flowMlS = 6.0f;  // abaixo da vazão mínima da bomba => duty mínimo
    FlowController low(tuning);
    CHECK(low.update(stage, sample, 0, duty) == Result::Ok && std::fabs(duty - 0.4f) < 1e-6f);

    // Bomba por PWM de hardware: aplicação imediata, allOff zera e desarma.
    FakeOutput heaterPin;
    FakePwm pwm;
    GpioActuators act(heaterPin, pwm, ActuatorConfig());
    act.begin();
    CHECK(pwm.duty == 0 && heaterPin.level == false);
    CHECK(act.setPump(0.5f) == Result::Unsafe && pwm.duty == 0);
    act.arm();
    CHECK(act.setPump(0.6f) == Result::Ok && std::fabs(pwm.duty - 0.6f) < 1e-6f && act.appliedPumpDuty() > 0.59f);
    act.tick(10);
    CHECK(std::fabs(pwm.duty - 0.6f) < 1e-6f);
    act.allOff();
    CHECK(pwm.duty == 0 && act.appliedPumpDuty() == 0);
    act.tick(20);
    CHECK(pwm.duty == 0);
}

void testBoardPins() {
    CHECK(boardConfigValid(BoardConfig()));
    CHECK(!boardOutputPinAllowed(12) && !boardOutputPinAllowed(6) && !boardOutputPinAllowed(34));
    CHECK(!boardOutputPinAllowed(1) && !boardOutputPinAllowed(40) && !boardOutputPinAllowed(-1));
    CHECK(boardInputPinAllowed(34) && !boardInputPinAllowed(9));
    BoardConfig c;
    c.heater = 12;
    CHECK(!boardConfigValid(c));
}

} // namespace

int main() {
    testJson();
    testConfigStore();
    testRecipeValidation();
    testRecipeCatalog();
    testSensors();
    testActuators();
    testSafetySupervisor();
    testTemperatureControl();
    testFlowControl();
    testLocalInterface();
    testBoardPins();
    testPrototypeWithoutWaterAndFlowSensors();
    std::printf("Domínio (JSON, NVS, receitas, sensores, atuadores, segurança, controle, UI local): OK\n");
    return 0;
}

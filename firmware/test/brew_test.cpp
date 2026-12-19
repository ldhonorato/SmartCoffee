// Máquina de estados do preparo com simulador de planta (issues #29, #30, #31).
// Nenhum driver real é compilado neste teste (ver scripts/test-host.sh).
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "coffee/core/BrewController.h"
#include "sim/Fixtures.h"
#include "sim/PlantSimulator.h"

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

const uint32_t kStepMs = 100;

struct Rig {
    PlantSimulator plant;
    ManualClock clock;
    SafetyController safety;
    TemperatureController thermal;
    FlowController flow;
    BrewController brew;
    std::vector<BrewState> visited;

    explicit Rig(uint32_t startMs = 0, const PlantParameters& p = PlantParameters(),
                 const BrewTimings& timings = testTimings())
        : plant(p), safety(testSafety()), thermal(testThermal()), flow(testFlow()),
          brew(plant, plant, safety, thermal, flow, timings) {
        clock.nowMs = startMs;
    }

    void step() {
        if (visited.empty() || visited.back() != brew.status().state) visited.push_back(brew.status().state);
        brew.tick(clock.nowMs);
        if (visited.empty() || visited.back() != brew.status().state) visited.push_back(brew.status().state);
        // Invariante: em repouso nenhuma saída pode estar ativa.
        if (!brew.active()) CHECK(!plant.anyOutputOn());
        plant.advance(kStepMs);
        clock.advance(kStepMs);
    }
    // Avança até o estado desejado (ou limite de tempo).
    bool runUntil(BrewState state, uint32_t maxMs = 600000) {
        for (uint32_t t = 0; t <= maxMs; t += kStepMs) {
            if (brew.status().state == state) return true;
            step();
        }
        return brew.status().state == state;
    }
    void run(uint32_t ms) {
        for (uint32_t t = 0; t < ms; t += kStepMs) step();
    }
};

void testCompletesOneAndFiveStages() {
    for (std::size_t stages = 1; stages <= kMaxStages; stages += 4) {
        Rig rig;
        const Recipe recipe = testRecipe(stages);
        rig.step();  // boot: Idle, saídas desligadas
        CHECK(rig.brew.status().state == BrewState::Idle && !rig.plant.armed());
        CHECK(rig.brew.start(recipe, testLimits()) == Result::Ok);
        CHECK(rig.brew.start(recipe, testLimits()) == Result::Busy);  // início duplicado
        CHECK(rig.brew.recipeInUse(recipe.id) && !rig.brew.recipeInUse("outra"));

        // Última pausa respeitada: Completed só após wait_s da última etapa.
        CHECK(rig.runUntil(BrewState::Dispensing));
        CHECK(std::fabs(rig.plant.temperatureC() - recipe.temperatureC) <= 2.5f);
        uint32_t lastWaitStart = 0;
        bool sawLastWait = false;
        for (uint32_t t = 0; t < 600000 && rig.brew.status().state != BrewState::Completed; t += kStepMs) {
            const Status& st = rig.brew.status();
            if (st.state == BrewState::Waiting && st.stageIndex + 1 == stages && !sawLastWait) {
                sawLastWait = true;
                lastWaitStart = rig.clock.nowMs;
            }
            CHECK(st.progress >= 0 && st.progress <= 1);
            rig.step();
        }
        const Status& done = rig.brew.status();
        CHECK(done.state == BrewState::Completed && done.fault == Fault::None && done.progress == 1);
        CHECK(sawLastWait && rig.clock.nowMs - lastWaitStart >= static_cast<uint32_t>(recipe.stages[stages - 1].waitS * 1000));
        CHECK(!rig.plant.anyOutputOn() && !rig.plant.armed());
        // Volume total dentro da tolerância por etapa (simulação).
        float total = 0;
        for (std::size_t i = 0; i < stages; ++i) total += recipe.stages[i].volumeMl;
        CHECK(std::fabs(rig.plant.dispensedMl() - total) <= 1.0f * static_cast<float>(stages) + 0.5f);
        CHECK(!rig.brew.recipeInUse(recipe.id));
        // Sequência de estados esperada.
        CHECK(rig.visited[0] == BrewState::Idle && rig.visited[1] == BrewState::PreCheck &&
              rig.visited[2] == BrewState::Heating && rig.visited[3] == BrewState::Dispensing &&
              rig.visited[4] == BrewState::Waiting && rig.visited.back() == BrewState::Completed);
        CHECK(rig.brew.start(recipe, testLimits()) == Result::Busy);  // exige reconhecimento
        CHECK(rig.brew.acknowledge() == Result::Ok && rig.brew.status().state == BrewState::Idle);
        CHECK(rig.brew.acknowledge() == Result::Conflict);
    }
}

void testRefusals() {
    Rig rig;
    rig.step();
    ValidationError error;
    CHECK(rig.brew.start(testRecipe(), RecipeLimits(), &error) == Result::Unsafe && error.field == "limits");
    Recipe invalid = testRecipe(2);
    invalid.stages[1].volumeMl = 0;
    CHECK(rig.brew.start(invalid, testLimits(), &error) == Result::Invalid && error.field == "stages[1].volume_ml");
    CHECK(rig.brew.status().state == BrewState::Idle);
    CHECK(rig.brew.cancel() == Result::Ok);  // idempotente em repouso

    // Controladores sem sintonia aprovada: preparo entra em erro sem energizar.
    PlantSimulator plant;
    SafetyController safety(testSafety());
    TemperatureController untuned;
    FlowController flow(testFlow());
    BrewController brew(plant, plant, safety, untuned, flow, testTimings());
    CHECK(brew.start(testRecipe(), testLimits()) == Result::Ok);
    for (int i = 0; i < 5; ++i) brew.tick(static_cast<uint32_t>(i) * 100);
    CHECK(brew.status().state == BrewState::Error && brew.status().fault == Fault::LimitsNotConfigured);
    CHECK(!plant.anyOutputOn());

    // Supervisor sem limites aprovados: PreCheck nunca libera.
    PlantSimulator plant2;
    SafetyController unconfigured;
    TemperatureController thermal(testThermal());
    BrewController brew2(plant2, plant2, unconfigured, thermal, flow, testTimings());
    CHECK(brew2.start(testRecipe(), testLimits()) == Result::Ok);
    for (uint32_t t = 0; t <= 3000; t += 100) brew2.tick(t);
    CHECK(brew2.status().state == BrewState::Error && brew2.status().fault == Fault::LimitsNotConfigured);
    CHECK(!plant2.armed());
}

void testSnapshot() {
    Rig rig;
    Recipe recipe = testRecipe(1);
    CHECK(rig.brew.start(recipe, testLimits()) == Result::Ok);
    recipe.stages[0].volumeMl = 300;  // alteração após o início não afeta a execução
    CHECK(rig.runUntil(BrewState::Completed));
    CHECK(rig.plant.dispensedMl() < 30);
}

void testCancelInEveryActiveState() {
    const BrewState states[] = {BrewState::PreCheck, BrewState::Heating, BrewState::Dispensing, BrewState::Waiting};
    for (std::size_t i = 0; i < 4; ++i) {
        Rig rig;
        CHECK(rig.brew.start(testRecipe(2), testLimits()) == Result::Ok);
        if (states[i] != BrewState::PreCheck) CHECK(rig.runUntil(states[i]));
        CHECK(rig.brew.status().state == states[i]);
        CHECK(rig.brew.cancel() == Result::Ok);
        // Saídas desligadas imediatamente, sem esperar o próximo tick.
        CHECK(!rig.plant.anyOutputOn() && !rig.plant.armed());
        CHECK(rig.brew.status().state == BrewState::Cancelled);
        rig.run(2000);
        CHECK(rig.brew.status().state == BrewState::Cancelled && !rig.plant.anyOutputOn());
        CHECK(rig.brew.cancel() == Result::Ok);
        CHECK(rig.brew.acknowledge() == Result::Ok && rig.brew.status().state == BrewState::Idle);
    }
}

struct FaultCase {
    const char* name;
    BrewState when;
    Fault expected;
};

void inject(Rig& rig, Fault fault) {
    switch (fault) {
        case Fault::NoWater: rig.plant.forceNoWater = true; break;
        case Fault::Sensor: rig.plant.temperatureDisconnected = true; break;
        case Fault::OverTemperature: rig.plant.setTemperature(99); break;
        case Fault::NoFlow: rig.plant.pumpStuck = true; break;
        case Fault::Actuator: rig.plant.heaterCommandFails = true; break;
        default: break;
    }
}

void clear(Rig& rig) {
    rig.plant.forceNoWater = false;
    rig.plant.temperatureDisconnected = false;
    rig.plant.pumpStuck = false;
    rig.plant.heaterCommandFails = false;
    rig.plant.freezeTimestamp = false;
    rig.plant.flowSensorInvalid = false;
    rig.plant.setTemperature(60);
}

void testFaults() {
    const FaultCase cases[] = {
        {"sem água no aquecimento", BrewState::Heating, Fault::NoWater},
        {"sem água no despejo", BrewState::Dispensing, Fault::NoWater},
        {"sensor desconectado no despejo", BrewState::Dispensing, Fault::Sensor},
        {"sensor desconectado na pausa", BrewState::Waiting, Fault::Sensor},
        {"sobretemperatura", BrewState::Heating, Fault::OverTemperature},
        {"bomba travada", BrewState::Dispensing, Fault::NoFlow},
        {"falha de comando do aquecedor", BrewState::Heating, Fault::Actuator},
    };
    for (std::size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        Rig rig;
        CHECK(rig.brew.start(testRecipe(2), testLimits()) == Result::Ok);
        CHECK(rig.runUntil(cases[i].when));
        inject(rig, cases[i].expected);
        // Prazo de resposta: falhas de amostra no próximo tick; NoFlow após stallTimeout.
        const uint32_t deadline = cases[i].expected == Fault::NoFlow ? testFlow().stallTimeoutMs + 500 : 300;
        CHECK(rig.runUntil(BrewState::Error, deadline));
        if (rig.brew.status().fault != cases[i].expected)
            std::fprintf(stderr, "caso '%s': falha %s\n", cases[i].name, faultName(rig.brew.status().fault));
        CHECK(rig.brew.status().fault == cases[i].expected);
        CHECK(!rig.plant.anyOutputOn() && !rig.plant.armed());
        // Falha prevalece: novo início e reconhecimento com causa presente são recusados.
        CHECK(rig.brew.start(testRecipe(1), testLimits()) == Result::Busy);
        if (cases[i].expected != Fault::NoFlow && cases[i].expected != Fault::Actuator) {
            rig.step();
            CHECK(rig.brew.acknowledge() == Result::Unsafe && rig.brew.status().state == BrewState::Error);
        }
        clear(rig);
        rig.step();
        CHECK(rig.brew.acknowledge() == Result::Ok && rig.brew.status().state == BrewState::Idle);
        // Reinício só com condições válidas: novo preparo volta a passar pelo PreCheck.
        CHECK(rig.brew.start(testRecipe(1), testLimits()) == Result::Ok);
        CHECK(rig.runUntil(BrewState::Completed));
    }

    // Amostra obsoleta (timestamp congelado).
    {
        Rig rig;
        CHECK(rig.brew.start(testRecipe(1), testLimits()) == Result::Ok);
        CHECK(rig.runUntil(BrewState::Heating));
        rig.plant.freezeTimestamp = true;
        CHECK(rig.runUntil(BrewState::Error, testSafety().maxSampleAgeMs + 300));
        CHECK(rig.brew.status().fault == Fault::Sensor && !rig.plant.anyOutputOn());
    }
    // Timeout de aquecimento (aquecedor sem efeito).
    {
        PlantParameters weak;
        weak.heaterPowerCPerS = 0;
        BrewTimings timings = testTimings();
        timings.maxHeatingMs = 10000;
        Rig rig(0, weak, timings);
        CHECK(rig.brew.start(testRecipe(1), testLimits()) == Result::Ok);
        CHECK(rig.runUntil(BrewState::Error, 12000));
        CHECK(rig.brew.status().fault == Fault::Timeout && !rig.plant.anyOutputOn());
    }
    // Pré-verificação: sem água no início => erro no prazo, sem armar as saídas.
    {
        Rig rig;
        rig.plant.forceNoWater = true;
        CHECK(rig.brew.start(testRecipe(1), testLimits()) == Result::Ok);
        rig.run(1000);
        CHECK(rig.brew.status().state == BrewState::PreCheck && !rig.plant.armed());
        CHECK(rig.runUntil(BrewState::Error, 1500));
        CHECK(rig.brew.status().fault == Fault::NoWater && !rig.plant.armed());
    }
    // Pré-verificação recupera se a água for colocada antes do prazo.
    {
        Rig rig;
        rig.plant.forceNoWater = true;
        CHECK(rig.brew.start(testRecipe(1), testLimits()) == Result::Ok);
        rig.run(1000);
        rig.plant.forceNoWater = false;
        CHECK(rig.runUntil(BrewState::Heating, 300));
    }
    // Reservatório esvaziando durante o despejo.
    {
        Rig rig;
        rig.plant.setReservoir(65);
        CHECK(rig.brew.start(testRecipe(2), testLimits()) == Result::Ok);
        CHECK(rig.runUntil(BrewState::Error));
        CHECK(rig.brew.status().fault == Fault::NoWater);
    }
}

void testClockOverflow() {
    // Começa 20 s antes do overflow de millis(): aquecimento atravessa a volta.
    Rig rig(0xffffffffu - 20000u);
    CHECK(rig.brew.start(testRecipe(3), testLimits()) == Result::Ok);
    CHECK(rig.runUntil(BrewState::Completed));
    CHECK(rig.clock.nowMs < 0x80000000u);  // de fato atravessou a volta
    CHECK(rig.brew.status().fault == Fault::None);
}

std::vector<CommandRecord> scenario() {
    Rig rig;
    CHECK(rig.brew.start(testRecipe(5), testLimits()) == Result::Ok);
    CHECK(rig.runUntil(BrewState::Completed));
    return rig.plant.log();
}

void testDeterminism() {
    const std::vector<CommandRecord> a = scenario();
    const std::vector<CommandRecord> b = scenario();
    CHECK(!a.empty() && a.size() == b.size());
    for (std::size_t i = 0; i < a.size(); ++i)
        CHECK(a[i].atMs == b[i].atMs && a[i].what == b[i].what && a[i].value == b[i].value);
}

void testBootDoesNotResume() {
    Rig rig;
    CHECK(rig.brew.start(testRecipe(2), testLimits()) == Result::Ok);
    CHECK(rig.runUntil(BrewState::Dispensing));
    // "Reset": nova instância sobre a mesma planta. Nada é retomado.
    rig.plant.allOff();  // o reset do MCU leva as saídas ao estado inativo (hardware)
    SafetyController safety(testSafety());
    TemperatureController thermal(testThermal());
    FlowController flow(testFlow());
    BrewController rebooted(rig.plant, rig.plant, safety, thermal, flow, testTimings());
    for (uint32_t t = 0; t < 5000; t += 100) {
        rebooted.tick(t);
        rig.plant.advance(100);
        CHECK(rebooted.status().state == BrewState::Idle && !rig.plant.anyOutputOn());
    }
}

void testColdModeAndHeatingRise() {
    // Sem permissão de aquecimento: pula o aquecimento, resistência sempre 0.
    {
        Rig rig;
        CHECK(rig.brew.setHeaterPermitted(false) == Result::Ok);
        CHECK(rig.brew.start(testRecipe(2), testLimits()) == Result::Ok);
        CHECK(rig.brew.setHeaterPermitted(true) == Result::Conflict);  // não libera no meio
        for (uint32_t t = 0; t < 120000 && rig.brew.status().state != BrewState::Completed; t += kStepMs) {
            rig.step();
            CHECK(rig.plant.heaterDuty() == 0 && rig.brew.status().heaterDuty == 0);
        }
        CHECK(rig.brew.status().state == BrewState::Completed && !rig.brew.status().heaterPermitted);
        CHECK(rig.plant.dispensedMl() > 40 && rig.plant.temperatureC() < 30);
        CHECK(rig.brew.acknowledge() == Result::Ok && rig.brew.setHeaterPermitted(true) == Result::Ok);
    }
    // Bloquear durante o preparo zera a resistência imediatamente.
    {
        Rig rig;
        CHECK(rig.brew.start(testRecipe(1), testLimits()) == Result::Ok);
        CHECK(rig.runUntil(BrewState::Heating));
        rig.run(1000);
        CHECK(rig.plant.heaterDuty() > 0);
        CHECK(rig.brew.setHeaterPermitted(false) == Result::Ok && rig.plant.heaterDuty() == 0);
    }
    // Resistência ligada sem a temperatura subir (sensor fora da água) => falha.
    {
        PlantParameters dead;
        dead.heaterPowerCPerS = 0;
        BrewTimings timings = testTimings();
        timings.heatingRiseWindowMs = 30000;
        timings.maxHeatingMs = 600000;
        Rig rig(0, dead, timings);
        CHECK(rig.brew.start(testRecipe(1), testLimits()) == Result::Ok);
        CHECK(rig.runUntil(BrewState::Error, 32000));
        CHECK(rig.brew.status().fault == Fault::Sensor && !rig.plant.anyOutputOn());
    }
    // Com aquecimento normal a verificação não atrapalha.
    {
        BrewTimings timings = testTimings();
        timings.heatingRiseWindowMs = 30000;
        Rig rig(0, PlantParameters(), timings);
        CHECK(rig.brew.start(testRecipe(1), testLimits()) == Result::Ok);
        CHECK(rig.runUntil(BrewState::Completed));
    }
}

} // namespace

int main() {
    testCompletesOneAndFiveStages();
    testRefusals();
    testSnapshot();
    testCancelInEveryActiveState();
    testFaults();
    testClockOverflow();
    testDeterminism();
    testBootDoesNotResume();
    testColdModeAndHeatingRise();
    std::printf("Preparo com simulador (estados, etapas, cancelamento, falhas, overflow): OK\n");
    return 0;
}

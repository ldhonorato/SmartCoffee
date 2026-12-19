#pragma once
// Parâmetros ILUSTRATIVOS apenas para testes. Não são limites aprovados.
#include "coffee/control/FlowController.h"
#include "coffee/control/SafetyController.h"
#include "coffee/control/TemperatureController.h"
#include "coffee/core/BrewController.h"
#include "coffee/models/Types.h"

namespace coffee {
namespace sim {

inline RecipeLimits testLimits() {
    RecipeLimits l;
    l.configured = true;
    l.minTemperatureC = 40; l.maxTemperatureC = 96;
    l.minVolumeMl = 5; l.maxVolumeMl = 300;
    l.minFlowMlS = 1; l.maxFlowMlS = 10;
    l.maxWaitS = 120;
    l.maxTotalVolumeMl = 600;
    return l;
}

inline SafetyLimits testSafety() {
    SafetyLimits s;
    s.configured = true;
    s.maxTemperatureC = 98;
    s.maxSampleAgeMs = 1500;
    return s;
}

inline TemperatureTuning testThermal() {
    TemperatureTuning t;
    t.configured = true;
    t.kp = 0.15f;
    t.ki = 0.01f;
    t.maxDuty = 1;
    return t;
}

inline FlowTuning testFlow() {
    FlowTuning f;
    f.configured = true;
    f.flowAtFullDutyMlS = 10;
    f.kp = 0.02f;
    f.ki = 0.01f;
    f.minDuty = 0.1f;
    f.maxDuty = 1;
    f.volumeToleranceMl = 0.5f;
    f.stallTimeoutMs = 2000;
    f.minProgressMl = 0.5f;
    return f;
}

inline BrewTimings testTimings() {
    BrewTimings t;
    t.preCheckTimeoutMs = 2000;
    t.maxHeatingMs = 300000;
    t.settleMs = 1000;
    t.temperatureToleranceC = 2;
    return t;
}

inline Recipe testRecipe(std::size_t stages = 3) {
    Recipe r;
    r.id = "v60-classico";
    r.name = "V60 Cl\xc3\xa1ssico";
    r.temperatureC = 70;
    r.stageCount = stages;
    for (std::size_t i = 0; i < stages; ++i) {
        r.stages[i].volumeMl = 20 + 5 * static_cast<float>(i);
        r.stages[i].flowMlS = 4;
        r.stages[i].waitS = 3;
    }
    return r;
}

} // namespace sim
} // namespace coffee

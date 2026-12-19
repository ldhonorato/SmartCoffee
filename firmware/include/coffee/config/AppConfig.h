#pragma once
// Parâmetros operacionais centralizados (F01). Por padrão NADA está aprovado:
// limites, segurança, sintonia e calibração ficam com configured=false e o
// firmware recusa receitas e preparo. Valores só podem ser habilitados em
// coffee/config/Calibration.h (ver Calibration.example.h) após os ensaios
// #24/#25/#26 e revisão registrada em docs/decisions.md.
#include "coffee/control/FlowController.h"
#include "coffee/control/SafetyController.h"
#include "coffee/control/TemperatureController.h"
#include "coffee/core/BrewController.h"
#include "coffee/drivers/Actuators.h"
#include "coffee/drivers/Sensors.h"
#include "coffee/models/Types.h"

#if defined(__has_include)
#if __has_include("coffee/config/Calibration.h")
#include "coffee/config/Calibration.h"
#endif
#endif

namespace coffee {

inline RecipeLimits appRecipeLimits() {
    RecipeLimits l;
#if defined(COFFEE_LIMITS_APPROVED)
    l.configured = true;
    l.minTemperatureC = COFFEE_LIMIT_MIN_TEMPERATURE_C;
    l.maxTemperatureC = COFFEE_LIMIT_MAX_TEMPERATURE_C;
    l.minVolumeMl = COFFEE_LIMIT_MIN_VOLUME_ML;
    l.maxVolumeMl = COFFEE_LIMIT_MAX_VOLUME_ML;
    l.minFlowMlS = COFFEE_LIMIT_MIN_FLOW_ML_S;
    l.maxFlowMlS = COFFEE_LIMIT_MAX_FLOW_ML_S;
    l.maxWaitS = COFFEE_LIMIT_MAX_WAIT_S;
    l.maxTotalVolumeMl = COFFEE_LIMIT_MAX_TOTAL_VOLUME_ML;
#endif
    return l;
}

inline SafetyLimits appSafetyLimits() {
    SafetyLimits s;
#if defined(COFFEE_SAFETY_APPROVED)
    s.configured = true;
    s.maxTemperatureC = COFFEE_SAFETY_MAX_TEMPERATURE_C;
    s.maxSampleAgeMs = COFFEE_SAFETY_MAX_SAMPLE_AGE_MS;
#endif
#if defined(COFFEE_NO_WATER_SENSOR)
    // Protótipo sem sensor de nível: decisão explícita e registrada (R1).
    s.requireWaterSensor = false;
#endif
    return s;
}

inline TemperatureTuning appTemperatureTuning() {
    TemperatureTuning t;
#if defined(COFFEE_THERMAL_APPROVED)
    t.configured = true;
    t.kp = COFFEE_THERMAL_KP;
    t.ki = COFFEE_THERMAL_KI;
    t.maxDuty = COFFEE_THERMAL_MAX_DUTY;
#endif
    return t;
}

inline FlowTuning appFlowTuning() {
    FlowTuning f;
#if defined(COFFEE_FLOW_APPROVED)
    f.configured = true;
    f.flowAtFullDutyMlS = COFFEE_FLOW_AT_FULL_DUTY_ML_S;
#if defined(COFFEE_FLOW_INTERCEPT_ML_S)
    f.flowInterceptMlS = COFFEE_FLOW_INTERCEPT_ML_S;
#endif
    f.kp = COFFEE_FLOW_KP;
    f.ki = COFFEE_FLOW_KI;
    f.minDuty = COFFEE_FLOW_MIN_DUTY;
    f.volumeToleranceMl = COFFEE_FLOW_VOLUME_TOLERANCE_ML;
#endif
    return f;
}

inline FlowSensorCalibration appFlowSensorCalibration() {
    FlowSensorCalibration c;
#if defined(COFFEE_FLOW_SENSOR_APPROVED)
    c.configured = true;
    c.pulsesPerMl = COFFEE_FLOW_SENSOR_PULSES_PER_ML;
    c.maxPlausibleFlowMlS = COFFEE_FLOW_SENSOR_MAX_PLAUSIBLE_ML_S;
#endif
    return c;
}

// Modelo da bomba para estimar vazão sem sensor (mesmos dados de COFFEE_FLOW_*).
inline PumpFlowModel appPumpFlowModel() {
    PumpFlowModel m;
#if defined(COFFEE_FLOW_APPROVED) && defined(COFFEE_FLOW_INTERCEPT_ML_S)
    m.configured = true;
    m.minDuty = COFFEE_FLOW_MIN_DUTY;
    m.interceptMlS = COFFEE_FLOW_INTERCEPT_ML_S;
    m.fullDutyMlS = COFFEE_FLOW_AT_FULL_DUTY_ML_S;
#endif
    return m;
}

inline BrewTimings appBrewTimings() {
    BrewTimings t;
#if defined(COFFEE_THERMAL_APPROVED)
    t.maxHeatingMs = COFFEE_BREW_MAX_HEATING_MS;
    t.temperatureToleranceC = COFFEE_BREW_TEMPERATURE_TOLERANCE_C;
#endif
#if defined(COFFEE_BREW_HEATING_RISE_WINDOW_MS)
    t.heatingRiseWindowMs = COFFEE_BREW_HEATING_RISE_WINDOW_MS;
    t.minHeatingRiseC = COFFEE_BREW_MIN_HEATING_RISE_C;
#endif
    return t;
}

} // namespace coffee

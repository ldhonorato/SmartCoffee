#include "coffee/control/SafetyController.h"

#include <cmath>

namespace coffee {

Fault SafetyController::check(const SensorSnapshot& sample, uint32_t nowMs) const {
    if (!limits_.configured || !std::isfinite(limits_.maxTemperatureC) || limits_.maxSampleAgeMs == 0)
        return Fault::LimitsNotConfigured;
    // Diferença sem sinal: amostras "do futuro" (relógio inconsistente) também são falha.
    const uint32_t age = static_cast<uint32_t>(nowMs - sample.sampledAtMs);
    if (age > limits_.maxSampleAgeMs) return Fault::Sensor;
    if (!sample.temperatureValid || !std::isfinite(sample.temperatureC)) return Fault::Sensor;
    // Sobretemperatura tem precedência sobre as demais causas hidráulicas.
    if (sample.temperatureC >= limits_.maxTemperatureC) return Fault::OverTemperature;
    if (!sample.flowValid) return Fault::Sensor;
    if (limits_.requireWaterSensor) {
        if (!sample.waterValid) return Fault::Sensor;
        if (!sample.waterPresent) return Fault::NoWater;
    }
    return Fault::None;
}

Result SafetyController::evaluate(const SensorSnapshot& sample, uint32_t nowMs, bool active) {
    const Fault cause = check(sample, nowMs);
    if (active && cause != Fault::None && latched_ == Fault::None) latched_ = cause;
    return cause == Fault::None && latched_ == Fault::None ? Result::Ok : Result::Unsafe;
}

void SafetyController::trip(Fault fault) {
    if (fault != Fault::None && latched_ == Fault::None) latched_ = fault;
}

Result SafetyController::acknowledge(const SensorSnapshot& sample, uint32_t nowMs) {
    if (latched_ == Fault::None) return Result::Ok;
    // Para falhas lógicas (timeout/atuador/vazão) exige-se ao menos condição
    // segura atual; a causa física é reavaliada pelo PreCheck no próximo início.
    if (check(sample, nowMs) != Fault::None) return Result::Unsafe;
    latched_ = Fault::None;
    return Result::Ok;
}

bool SafetyController::enforce(Actuators& actuators) const {
    if (latched_ == Fault::None) return false;
    actuators.allOff();
    return true;
}

} // namespace coffee

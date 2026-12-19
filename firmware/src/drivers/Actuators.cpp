#include "coffee/drivers/Actuators.h"

#include <cmath>

namespace coffee {

bool TimeProportionalOutput::active(uint32_t nowMs) {
    if (!(duty_ > 0)) {
        started_ = false;
        return false;
    }
    if (!started_ || static_cast<uint32_t>(nowMs - windowStartMs_) >= windowMs_) {
        started_ = true;
        windowStartMs_ = nowMs;
        const float clamped = duty_ > 1 ? 1 : duty_;
        onMs_ = static_cast<uint32_t>(clamped * static_cast<float>(windowMs_) + 0.5f);
        if (onMs_ < minOnMs_) onMs_ = 0;  // pulsos curtos demais não são aplicados
    }
    return static_cast<uint32_t>(nowMs - windowStartMs_) < onMs_;
}

GpioActuators::GpioActuators(DigitalOutput& heater, DigitalOutput& pump, const ActuatorConfig& config)
    : heaterPin_(heater), pumpPin_(&pump), config_(config),
      heater_(config.heaterWindowMs, config.heaterMinOnMs), pump_(config.pumpWindowMs) {}

GpioActuators::GpioActuators(DigitalOutput& heater, PwmChannel& pumpPwm, const ActuatorConfig& config)
    : heaterPin_(heater), pumpPwm_(&pumpPwm), config_(config),
      heater_(config.heaterWindowMs, config.heaterMinOnMs), pump_(config.pumpWindowMs) {}

void GpioActuators::writePump(bool active) {
    if (pumpPwm_) pumpPwm_->setDuty(active && armed_ ? pump_.duty() : 0.0f);
    else pumpPin_->write(active ? config_.pumpActiveHigh : !config_.pumpActiveHigh);
}

void GpioActuators::begin() { allOff(); }

Result GpioActuators::command(TimeProportionalOutput& output, float duty, float maxDuty) {
    if (!std::isfinite(duty) || duty < 0 || duty > 1) return Result::Invalid;
    if (duty > 0 && !armed_) return Result::Unsafe;
    output.setDuty(duty > maxDuty ? maxDuty : duty);
    return Result::Ok;
}

Result GpioActuators::setHeater(float duty) {
    const Result result = command(heater_, duty, config_.maxHeaterDuty);
    if (result == Result::Ok && !(heater_.duty() > 0)) {
        heater_.stop();
        heaterPin_.write(!config_.heaterActiveHigh);
    }
    return result;
}

Result GpioActuators::setPump(float duty) {
    const Result result = command(pump_, duty, config_.maxPumpDuty);
    if (result == Result::Ok && !(pump_.duty() > 0)) {
        pump_.stop();
        writePump(false);
    } else if (result == Result::Ok && pumpPwm_) {
        writePump(true);  // PWM de hardware: aplica imediatamente
    }
    return result;
}

void GpioActuators::allOff() {
    armed_ = false;
    heater_.stop();
    pump_.stop();
    heaterPin_.write(!config_.heaterActiveHigh);
    writePump(false);
}

Result GpioActuators::arm() {
    armed_ = true;
    return Result::Ok;
}

void GpioActuators::tick(uint32_t nowMs) { apply(nowMs); }

void GpioActuators::apply(uint32_t nowMs) {
    if (!armed_) {
        heaterPin_.write(!config_.heaterActiveHigh);
        writePump(false);
        return;
    }
    const bool heaterOn = heater_.active(nowMs);
    heaterPin_.write(heaterOn ? config_.heaterActiveHigh : !config_.heaterActiveHigh);
    if (pumpPwm_) writePump(pump_.duty() > 0);
    else writePump(pump_.active(nowMs));
}

} // namespace coffee

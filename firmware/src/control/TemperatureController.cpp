#include "coffee/control/TemperatureController.h"

#include <cmath>

namespace coffee {

void TemperatureController::reset() {
    integral_ = 0;
    started_ = false;
    lastMs_ = 0;
}

Result TemperatureController::update(float targetC, const SensorSnapshot& sample, uint32_t nowMs, float& duty) {
    duty = 0;
    if (!tuning_.configured || !std::isfinite(tuning_.kp) || !std::isfinite(tuning_.ki) ||
        !(tuning_.maxDuty > 0) || tuning_.maxDuty > 1)
        return Result::NotImplemented;
    if (!std::isfinite(targetC) || !sample.temperatureValid || !std::isfinite(sample.temperatureC)) {
        reset();
        return Result::Failed;
    }

    uint32_t dtMs = 0;
    if (started_) dtMs = static_cast<uint32_t>(nowMs - lastMs_);
    if (dtMs > tuning_.maxDtMs) dtMs = 0;  // não integra sobre um atraso anormal
    started_ = true;
    lastMs_ = nowMs;

    const float error = targetC - sample.temperatureC;
    if (sample.temperatureC >= targetC + tuning_.cutoffAboveC) {
        // Bem acima da referência: zera a saída e descarrega o integrador.
        integral_ = 0;
        return Result::Ok;
    }

    const float proportional = tuning_.kp * error;
    const float candidate = integral_ + tuning_.ki * error * static_cast<float>(dtMs) / 1000.0f;
    const float unsaturated = proportional + candidate;
    // Integração condicional: não acumula quando isso empurraria mais para a saturação.
    const bool pushingHigh = unsaturated > tuning_.maxDuty && error > 0;
    const bool pushingLow = unsaturated < 0 && error < 0;
    if (!pushingHigh && !pushingLow) integral_ = candidate;
    if (integral_ < 0) integral_ = 0;
    if (integral_ > tuning_.maxDuty) integral_ = tuning_.maxDuty;

    float output = proportional + integral_;
    if (output < 0) output = 0;
    if (output > tuning_.maxDuty) output = tuning_.maxDuty;
    duty = output;
    return Result::Ok;
}

} // namespace coffee

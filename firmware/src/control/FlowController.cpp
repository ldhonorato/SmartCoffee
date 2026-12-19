#include "coffee/control/FlowController.h"

#include <cmath>

namespace coffee {

void FlowController::reset() {
    started_ = false;
    done_ = false;
    fault_ = Fault::None;
    baselineMl_ = 0;
    stageVolumeMl_ = 0;
    integral_ = 0;
}

Result FlowController::update(const Stage& stage, const SensorSnapshot& sample, uint32_t nowMs, float& duty) {
    duty = 0;
    if (!tuning_.configured || !(tuning_.flowAtFullDutyMlS > tuning_.flowInterceptMlS) ||
        !(tuning_.flowInterceptMlS >= 0) || !(tuning_.maxDuty > 0) || tuning_.maxDuty > 1)
        return Result::NotImplemented;
    if (fault_ != Fault::None) return Result::Failed;
    if (done_) return Result::Ok;
    if (!std::isfinite(stage.volumeMl) || !std::isfinite(stage.flowMlS) || !(stage.volumeMl > 0) ||
        !(stage.flowMlS > 0)) {
        fault_ = Fault::Sensor;
        return Result::Invalid;
    }
    if (!sample.flowValid || !std::isfinite(sample.volumeMl) || !std::isfinite(sample.flowMlS)) {
        fault_ = Fault::Sensor;
        return Result::Failed;
    }

    if (!started_) {
        started_ = true;
        baselineMl_ = sample.volumeMl;
        startMs_ = lastMs_ = progressMarkMs_ = nowMs;
        progressMarkMl_ = 0;
    }
    stageVolumeMl_ = sample.volumeMl - baselineMl_;
    if (stageVolumeMl_ < 0) stageVolumeMl_ = 0;

    if (stageVolumeMl_ >= stage.volumeMl - tuning_.volumeToleranceMl) {
        done_ = true;
        return Result::Ok;
    }

    // Prazo da etapa calculado a partir do volume e da vazão pedidos.
    const float expectedMs = stage.volumeMl / stage.flowMlS * 1000.0f * tuning_.timeoutFactor;
    const uint32_t elapsed = static_cast<uint32_t>(nowMs - startMs_);
    if (static_cast<float>(elapsed) > expectedMs + static_cast<float>(tuning_.timeoutMarginMs)) {
        fault_ = Fault::Timeout;
        return Result::Failed;
    }

    // Estagnação: bomba comandada sem ganho mínimo de volume na janela.
    if (stageVolumeMl_ - progressMarkMl_ >= tuning_.minProgressMl) {
        progressMarkMl_ = stageVolumeMl_;
        progressMarkMs_ = nowMs;
    } else if (static_cast<uint32_t>(nowMs - progressMarkMs_) >= tuning_.stallTimeoutMs) {
        fault_ = Fault::NoFlow;
        return Result::Failed;
    }

    uint32_t dtMs = static_cast<uint32_t>(nowMs - lastMs_);
    if (dtMs > tuning_.maxDtMs) dtMs = 0;
    lastMs_ = nowMs;

    const float error = stage.flowMlS - sample.flowMlS;
    // Inverso do modelo linear da bomba (intercepto 0 = proporcional).
    const float feedforward = (stage.flowMlS - tuning_.flowInterceptMlS) /
                              (tuning_.flowAtFullDutyMlS - tuning_.flowInterceptMlS);
    const float candidate = integral_ + tuning_.ki * error * static_cast<float>(dtMs) / 1000.0f;
    const float unsaturated = feedforward + tuning_.kp * error + candidate;
    if (!((unsaturated > tuning_.maxDuty && error > 0) || (unsaturated < tuning_.minDuty && error < 0)))
        integral_ = candidate;

    float output = feedforward + tuning_.kp * error + integral_;
    if (output < tuning_.minDuty) output = tuning_.minDuty;  // abaixo disso não há escoamento
    if (output > tuning_.maxDuty) output = tuning_.maxDuty;
    duty = output;
    return Result::Ok;
}

} // namespace coffee

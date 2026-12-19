#include "coffee/core/BrewController.h"

#include <cmath>

namespace coffee {

BrewController::BrewController(Sensors& sensors, Actuators& actuators, SafetyController& safety,
                               TemperatureController& temperature, FlowController& flow,
                               const BrewTimings& timings)
    : sensors_(sensors), actuators_(actuators), safety_(safety), temperature_(temperature), flow_(flow),
      timings_(timings) {}

bool BrewController::active() const {
    switch (status_.state) {
        case BrewState::PreCheck:
        case BrewState::Heating:
        case BrewState::Dispensing:
        case BrewState::Waiting: return true;
        default: return false;
    }
}

Result BrewController::setHeaterPermitted(bool permitted) {
    if (permitted && !heaterPermitted_ && active()) return Result::Conflict;
    heaterPermitted_ = permitted;
    status_.heaterPermitted = permitted;
    if (!permitted) {
        actuators_.setHeater(0);  // efeito imediato, mesmo durante o preparo
        status_.heaterDuty = 0;
        temperature_.reset();
    }
    return Result::Ok;
}

bool BrewController::recipeInUse(const std::string& id) const { return active() && recipe_.id == id; }

Result BrewController::start(const Recipe& recipe, const RecipeLimits& limits, ValidationError* error) {
    if (status_.state != BrewState::Idle) return Result::Busy;
    if (!limits.configured) {
        if (error) { error->field = "limits"; error->reason = "not_configured"; }
        return Result::Unsafe;
    }
    if (validateRecipe(recipe, limits, error) != Result::Ok) return Result::Invalid;
    if (safety_.tripped()) return Result::Unsafe;

    recipe_ = recipe;  // snapshot: alterações posteriores no catálogo não afetam a execução
    for (std::size_t i = recipe_.stageCount; i < kMaxStages; ++i) recipe_.stages[i] = Stage();
    status_ = Status();
    status_.heaterPermitted = heaterPermitted_;
    status_.state = BrewState::PreCheck;
    status_.recipeId = recipe_.id;
    status_.stageCount = recipe_.stageCount;
    status_.targetTemperatureC = recipe_.temperatureC;
    for (std::size_t i = 0; i < recipe_.stageCount; ++i) status_.totalVolumeMl += recipe_.stages[i].volumeMl;
    status_.sensors = lastSample_;
    dispensedBeforeStageMl_ = 0;
    settling_ = false;
    phasePending_ = true;  // o prazo do PreCheck começa no próximo tick
    temperature_.reset();
    flow_.reset();
    stopOutputs();
    return Result::Ok;
}

Result BrewController::cancel() {
    if (!active()) return Result::Ok;
    stopOutputs();
    status_.state = BrewState::Cancelled;
    status_.fault = Fault::None;
    status_.waitRemainingS = 0;
    return Result::Ok;
}

Result BrewController::acknowledge() {
    switch (status_.state) {
        case BrewState::Completed:
        case BrewState::Cancelled:
            break;
        case BrewState::Error:
            if (!ticked_ || safety_.acknowledge(lastSample_, lastNowMs_) != Result::Ok) return Result::Unsafe;
            break;
        default:
            return Result::Conflict;
    }
    stopOutputs();
    const SensorSnapshot sample = status_.sensors;
    status_ = Status();
    status_.heaterPermitted = heaterPermitted_;
    status_.sensors = sample;
    return Result::Ok;
}

void BrewController::stopOutputs() {
    actuators_.allOff();
    temperature_.reset();
    flow_.reset();
    status_.heaterDuty = 0;
    status_.pumpDuty = 0;
}

void BrewController::enter(BrewState state, uint32_t nowMs) {
    status_.state = state;
    phaseStartMs_ = nowMs;
    settling_ = false;
    riseTracking_ = false;
}

void BrewController::fail(Fault fault, uint32_t nowMs) {
    stopOutputs();
    safety_.trip(fault);
    status_.fault = safety_.fault() != Fault::None ? safety_.fault() : fault;
    status_.waitRemainingS = 0;
    enter(BrewState::Error, nowMs);
}

bool BrewController::atTarget(const SensorSnapshot& sample) const {
    return sample.temperatureValid &&
           std::fabs(sample.temperatureC - recipe_.temperatureC) <= timings_.temperatureToleranceC;
}

// Controle térmico supervisionado; false quando entrou em falha.
bool BrewController::heat(const SensorSnapshot& sample, uint32_t nowMs) {
    float duty = 0;
    if (!heaterPermitted_) {
        // Modo "a frio": resistência sempre em zero.
        if (actuators_.setHeater(0) != Result::Ok) {
            fail(Fault::Actuator, nowMs);
            return false;
        }
        status_.heaterDuty = 0;
        return true;
    }
    const Result result = temperature_.update(recipe_.temperatureC, sample, nowMs, duty);
    if (result != Result::Ok) {
        fail(result == Result::NotImplemented ? Fault::LimitsNotConfigured : Fault::Sensor, nowMs);
        return false;
    }
    if (actuators_.setHeater(duty) != Result::Ok) {
        fail(Fault::Actuator, nowMs);
        return false;
    }
    status_.heaterDuty = duty;
    return true;
}

void BrewController::beginStage(BrewState next, uint32_t nowMs) {
    flow_.reset();
    status_.stageVolumeMl = 0;
    enter(next, nowMs);
}

void BrewController::updateProgress() {
    status_.dispensedMl = dispensedBeforeStageMl_ + status_.stageVolumeMl;
    if (status_.totalVolumeMl > 0) {
        float progress = status_.dispensedMl / status_.totalVolumeMl;
        status_.progress = progress < 0 ? 0 : (progress > 1 ? 1 : progress);
    }
}

void BrewController::tick(uint32_t nowMs) {
    const SensorSnapshot sample = sensors_.read(nowMs);
    lastSample_ = sample;
    lastNowMs_ = nowMs;
    ticked_ = true;
    status_.sensors = sample;

    if (phasePending_) {
        phasePending_ = false;
        phaseStartMs_ = nowMs;
    }

    // PreCheck não retém falhas: aguarda condições válidas até o prazo.
    const bool running = active() && status_.state != BrewState::PreCheck;
    // Falha detectada na amostra prevalece sobre qualquer transição deste tick.
    if (safety_.evaluate(sample, nowMs, running) != Result::Ok && running && safety_.tripped()) {
        fail(safety_.fault(), nowMs);
    }

    const uint32_t inPhase = static_cast<uint32_t>(nowMs - phaseStartMs_);
    switch (status_.state) {
        case BrewState::Idle:
        case BrewState::Completed:
        case BrewState::Cancelled:
        case BrewState::Error:
            // Estados de repouso: reafirma saídas desligadas a cada ciclo.
            actuators_.allOff();
            break;

        case BrewState::PreCheck: {
            if (safety_.check(sample, nowMs) == Fault::None) {
                if (actuators_.arm() != Result::Ok) {
                    fail(Fault::Actuator, nowMs);
                    break;
                }
                if (actuators_.setPump(0) != Result::Ok) {
                    fail(Fault::Actuator, nowMs);
                    break;
                }
                temperature_.reset();
                enter(BrewState::Heating, nowMs);
            } else if (inPhase >= timings_.preCheckTimeoutMs) {
                const Fault cause = safety_.check(sample, nowMs);
                fail(cause == Fault::None ? Fault::Timeout : cause, nowMs);
            }
            break;
        }

        case BrewState::Heating: {
            if (actuators_.setPump(0) != Result::Ok) {
                fail(Fault::Actuator, nowMs);
                break;
            }
            status_.pumpDuty = 0;
            if (!heat(sample, nowMs)) break;
            if (!heaterPermitted_) {
                // Teste a frio: não há o que aquecer; segue direto para o despejo.
                beginStage(BrewState::Dispensing, nowMs);
                break;
            }
            // Aquecimento sem efeito => falha (sem corte térmico, é a proteção
            // contra resistência ligada com o sensor fora da água).
            if (timings_.heatingRiseWindowMs > 0 && sample.temperatureValid &&
                recipe_.temperatureC - sample.temperatureC > timings_.riseCheckMarginC) {
                if (!riseTracking_) {
                    riseTracking_ = true;
                    riseStartMs_ = nowMs;
                    riseStartC_ = sample.temperatureC;
                } else if (static_cast<uint32_t>(nowMs - riseStartMs_) >= timings_.heatingRiseWindowMs) {
                    if (sample.temperatureC - riseStartC_ < timings_.minHeatingRiseC) {
                        fail(Fault::Sensor, nowMs);
                        break;
                    }
                    riseStartMs_ = nowMs;
                    riseStartC_ = sample.temperatureC;
                }
            } else {
                riseTracking_ = false;
            }
            if (atTarget(sample)) {
                if (!settling_) {
                    settling_ = true;
                    settleStartMs_ = nowMs;
                }
                if (static_cast<uint32_t>(nowMs - settleStartMs_) >= timings_.settleMs) {
                    beginStage(BrewState::Dispensing, nowMs);
                    break;
                }
            } else {
                settling_ = false;
            }
            if (inPhase >= timings_.maxHeatingMs) fail(Fault::Timeout, nowMs);
            break;
        }

        case BrewState::Dispensing: {
            if (!heat(sample, nowMs)) break;
            float duty = 0;
            const Result result = flow_.update(recipe_.stages[status_.stageIndex], sample, nowMs, duty);
            status_.stageVolumeMl = flow_.stageVolumeMl();
            if (result != Result::Ok) {
                fail(result == Result::NotImplemented ? Fault::LimitsNotConfigured :
                     (flow_.fault() != Fault::None ? flow_.fault() : Fault::NoFlow), nowMs);
                break;
            }
            if (flow_.done()) duty = 0;
            if (actuators_.setPump(duty) != Result::Ok) {
                fail(Fault::Actuator, nowMs);
                break;
            }
            status_.pumpDuty = duty;
            if (flow_.done()) {
                updateProgress();
                dispensedBeforeStageMl_ = status_.dispensedMl;
                status_.stageVolumeMl = 0;
                enter(BrewState::Waiting, nowMs);
                status_.waitRemainingS = recipe_.stages[status_.stageIndex].waitS;
            }
            break;
        }

        case BrewState::Waiting: {
            if (actuators_.setPump(0) != Result::Ok) {
                fail(Fault::Actuator, nowMs);
                break;
            }
            status_.pumpDuty = 0;
            if (timings_.holdTemperatureWhileWaiting) {
                if (!heat(sample, nowMs)) break;
            } else if (actuators_.setHeater(0) != Result::Ok) {
                fail(Fault::Actuator, nowMs);
                break;
            } else {
                status_.heaterDuty = 0;
            }
            const float waitMs = recipe_.stages[status_.stageIndex].waitS * 1000.0f;
            const float remaining = (waitMs - static_cast<float>(inPhase)) / 1000.0f;
            status_.waitRemainingS = remaining > 0 ? remaining : 0;
            if (static_cast<float>(inPhase) >= waitMs) {
                status_.waitRemainingS = 0;
                if (status_.stageIndex + 1 >= recipe_.stageCount) {
                    stopOutputs();
                    status_.progress = 1;
                    enter(BrewState::Completed, nowMs);
                } else {
                    ++status_.stageIndex;
                    beginStage(atTarget(sample) ? BrewState::Dispensing : BrewState::Heating, nowMs);
                }
            }
            break;
        }
    }

    if (active()) updateProgress();
    status_.heaterPermitted = heaterPermitted_;
    actuators_.tick(nowMs);
}

} // namespace coffee

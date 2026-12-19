#include "coffee/models/Types.h"

namespace coffee {
// Serialização estável (snake_case) usada pela API e pelos registros.
const char* resultName(Result result) {
    switch (result) {
        case Result::Ok: return "ok";
        case Result::NotImplemented: return "not_implemented";
        case Result::Invalid: return "invalid";
        case Result::Unsafe: return "unsafe";
        case Result::NotFound: return "not_found";
        case Result::Busy: return "busy";
        case Result::Failed: return "failed";
        case Result::Conflict: return "conflict";
        case Result::NoSpace: return "no_space";
    }
    return "unknown";
}

const char* brewStateName(BrewState state) {
    switch (state) {
        case BrewState::Idle: return "idle";
        case BrewState::PreCheck: return "pre_check";
        case BrewState::Heating: return "heating";
        case BrewState::Dispensing: return "dispensing";
        case BrewState::Waiting: return "waiting";
        case BrewState::Completed: return "completed";
        case BrewState::Cancelled: return "cancelled";
        case BrewState::Error: return "error";
    }
    return "unknown";
}

const char* faultName(Fault fault) {
    switch (fault) {
        case Fault::None: return "none";
        case Fault::NotImplemented: return "not_implemented";
        case Fault::NoWater: return "no_water";
        case Fault::Sensor: return "sensor";
        case Fault::OverTemperature: return "over_temperature";
        case Fault::Timeout: return "timeout";
        case Fault::Actuator: return "actuator";
        case Fault::NoFlow: return "no_flow";
        case Fault::LimitsNotConfigured: return "limits_not_configured";
    }
    return "unknown";
}
} // namespace coffee

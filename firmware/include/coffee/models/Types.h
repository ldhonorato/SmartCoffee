#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace coffee {
constexpr std::size_t kMaxStages = 5;
enum class Result { Ok, NotImplemented, Invalid, Unsafe, NotFound, Busy, Failed };
enum class BrewState { Idle, PreCheck, Heating, Dispensing, Waiting, Completed, Cancelled, Error };
enum class Fault { None, NotImplemented, NoWater, Sensor, OverTemperature, Timeout, Actuator };
struct Stage { float volumeMl = 0; float flowMlS = 0; float waitS = 0; };
struct Recipe {
    std::string id;
    std::string name;
    float temperatureC = 0;
    std::size_t stageCount = 0;
    std::array<Stage, kMaxStages> stages{};
};
struct RecipeLimits {
    // TODO: definir limites após caracterização; configured=false impede uso real.
    bool configured = false;
    float minTemperatureC = 0, maxTemperatureC = 0;
    float minVolumeMl = 0, maxVolumeMl = 0;
    float minFlowMlS = 0, maxFlowMlS = 0;
    float maxWaitS = 0;
};
struct SensorSnapshot {
    bool valid = false;
    bool waterPresent = false;
    float temperatureC = 0, flowMlS = 0, volumeMl = 0;
    uint32_t sampledAtMs = 0;
};
struct Status {
    BrewState state = BrewState::Idle;
    Fault fault = Fault::NotImplemented;
    SensorSnapshot sensors{};
    float targetTemperatureC = 0, progress = 0;
    std::size_t stageIndex = 0;
};
struct NetworkConfig { std::string ssid; std::string password; };
} // namespace coffee

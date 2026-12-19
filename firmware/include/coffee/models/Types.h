#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace coffee {
constexpr std::size_t kMaxStages = 5;
// Limites de strings (decisão F01, ver docs/decisions.md). Medidos em bytes UTF-8.
constexpr std::size_t kMaxRecipeIdBytes = 32;
constexpr std::size_t kMaxRecipeNameBytes = 48;
constexpr std::size_t kMaxRecipes = 16;

// Conflict: estado incompatível/duplicidade. NoSpace: capacidade esgotada.
enum class Result { Ok, NotImplemented, Invalid, Unsafe, NotFound, Busy, Failed, Conflict, NoSpace };
enum class BrewState { Idle, PreCheck, Heating, Dispensing, Waiting, Completed, Cancelled, Error };
// Uma falha ativa nunca é apagada por um erro de operação (Result).
enum class Fault { None, NotImplemented, NoWater, Sensor, OverTemperature, Timeout, Actuator, NoFlow, LimitsNotConfigured };

struct Stage { float volumeMl = 0; float flowMlS = 0; float waitS = 0; };
struct Recipe {
    std::string id;
    std::string name;
    float temperatureC = 0;
    std::size_t stageCount = 0;
    std::array<Stage, kMaxStages> stages{};
};
struct RecipeLimits {
    // configured=false impede aceite de receitas e início de preparo.
    // Valores só podem ser aprovados após caracterização (#25/#26).
    bool configured = false;
    float minTemperatureC = 0, maxTemperatureC = 0;
    float minVolumeMl = 0, maxVolumeMl = 0;
    float minFlowMlS = 0, maxFlowMlS = 0;
    float maxWaitS = 0;
    float maxTotalVolumeMl = 0;
};
struct SensorSnapshot {
    // valid = todas as grandezas abaixo válidas. Leituras inválidas não são zero real.
    bool valid = false;
    bool temperatureValid = false;
    bool flowValid = false;
    bool waterValid = false;   // a leitura do nível é confiável
    bool waterPresent = false;
    bool flowEstimated = false; // vazão/volume vindos do modelo da bomba, não de sensor
    float temperatureC = 0, flowMlS = 0, volumeMl = 0;
    uint32_t sampledAtMs = 0;  // instante da aquisição (millis), não da leitura
};
struct Status {
    BrewState state = BrewState::Idle;
    Fault fault = Fault::None;
    SensorSnapshot sensors{};
    float targetTemperatureC = 0, progress = 0;
    std::size_t stageIndex = 0;   // base zero; significativo durante a execução
    std::size_t stageCount = 0;
    std::string recipeId;
    float stageVolumeMl = 0;      // volume dispensado na etapa atual
    float dispensedMl = 0;        // volume total dispensado no preparo
    float totalVolumeMl = 0;
    float waitRemainingS = 0;
    float heaterDuty = 0, pumpDuty = 0;
    bool heaterPermitted = true;
};
struct NetworkConfig { std::string ssid; std::string password; };

const char* resultName(Result result);
const char* brewStateName(BrewState state);
const char* faultName(Fault fault);
} // namespace coffee

#pragma once
#include "coffee/control/FlowController.h"
#include "coffee/control/SafetyController.h"
#include "coffee/control/TemperatureController.h"
#include "coffee/drivers/Actuators.h"
#include "coffee/drivers/Sensors.h"
#include "coffee/models/Types.h"
#include "coffee/services/RecipeManager.h"

namespace coffee {

// Prazos e tolerâncias da execução (a aprovar após #25/#26).
struct BrewTimings {
    uint32_t preCheckTimeoutMs = 5000;
    uint32_t maxHeatingMs = 600000;      // aquecimento máximo por fase
    uint32_t settleMs = 3000;            // tempo dentro da tolerância para aceitar a temperatura
    float temperatureToleranceC = 2.0f;
    bool holdTemperatureWhileWaiting = true;
};

// Máquina de estados explícita do preparo (RF03 / issues #30 e #31).
// Idle -> PreCheck -> Heating -> Dispensing -> Waiting -> (Heating|Dispensing)...
// -> Completed. Falha prevalece sobre qualquer comando; Cancelled/Completed/Error
// mantêm as saídas desligadas até acknowledge(). Nada é retomado após boot.
// A execução usa a cópia da receita feita em start() e não depende da rede.
class BrewController : public RecipeUsage {
public:
    BrewController(Sensors& sensors, Actuators& actuators, SafetyController& safety,
                   TemperatureController& temperature, FlowController& flow,
                   const BrewTimings& timings = BrewTimings());

    // Ok: receita copiada, PreCheck no próximo tick. Busy: preparo em andamento
    // ou aguardando reconhecimento. Invalid: receita inválida (erro preenchido).
    // Unsafe: falha retida ou limites não configurados.
    Result start(const Recipe& recipe, const RecipeLimits& limits, ValidationError* error = nullptr);
    // Idempotente: Ok também quando não há preparo ativo.
    Result cancel();
    // Completed/Cancelled -> Idle. Error -> Idle somente sem causa presente (Unsafe).
    // Conflict nos demais estados.
    Result acknowledge();
    void tick(uint32_t nowMs);
    const Status& status() const { return status_; }
    bool active() const;
    bool recipeInUse(const std::string& id) const override;

private:
    void enter(BrewState state, uint32_t nowMs);
    void fail(Fault fault, uint32_t nowMs);
    void stopOutputs();
    bool heat(const SensorSnapshot& sample, uint32_t nowMs);
    bool atTarget(const SensorSnapshot& sample) const;
    void beginStage(BrewState next, uint32_t nowMs);
    void updateProgress();

    Sensors& sensors_;
    Actuators& actuators_;
    SafetyController& safety_;
    TemperatureController& temperature_;
    FlowController& flow_;
    BrewTimings timings_;
    Recipe recipe_;
    Status status_;
    bool phasePending_ = false;
    uint32_t phaseStartMs_ = 0;
    bool settling_ = false;
    uint32_t settleStartMs_ = 0;
    float dispensedBeforeStageMl_ = 0;
    SensorSnapshot lastSample_;
    uint32_t lastNowMs_ = 0;
    bool ticked_ = false;
};

} // namespace coffee

#pragma once
#include "coffee/drivers/Actuators.h"
#include "coffee/models/Types.h"

namespace coffee {

// Limites do supervisor (RF05 / issue #22). configured=false mantém o sistema
// bloqueado: os valores só podem ser aprovados após #4/#24/#25.
struct SafetyLimits {
    bool configured = false;
    float maxTemperatureC = 0;     // sobretemperatura do firmware (abaixo do corte independente)
    uint32_t maxSampleAgeMs = 0;   // amostra mais antiga que isso = falha de sensor
    // false SOMENTE em protótipo sem sensor de nível: a falta de água deixa de
    // ser detectada pelo firmware e depende do corte térmico independente (R1).
    bool requireWaterSensor = true;
};

// Supervisor de falhas. Avalia cada amostra; durante preparo (`active`) a
// primeira causa encontrada é RETIDA até reconhecimento explícito com a causa
// ausente. Erros de operação nunca apagam uma falha retida.
class SafetyController {
public:
    SafetyController() {}
    explicit SafetyController(const SafetyLimits& limits) : limits_(limits) {}

    // Ok: nenhuma causa presente e nenhuma falha retida. Unsafe caso contrário.
    Result evaluate(const SensorSnapshot& sample, uint32_t nowMs, bool active = false);
    // Causa presente na amostra, sem efeito colateral (None = condição segura).
    Fault check(const SensorSnapshot& sample, uint32_t nowMs) const;
    // Retém uma falha detectada por outro módulo (timeout, atuador, vazão).
    void trip(Fault fault);
    bool tripped() const { return latched_ != Fault::None; }
    Fault fault() const { return latched_; }
    // Ok somente se a causa não estiver mais presente; Unsafe mantém a falha.
    Result acknowledge(const SensorSnapshot& sample, uint32_t nowMs);
    // Desliga as saídas quando houver falha retida. Retorna true se desligou.
    bool enforce(Actuators& actuators) const;
    const SafetyLimits& limits() const { return limits_; }

private:
    SafetyLimits limits_;
    Fault latched_ = Fault::None;
};

} // namespace coffee

#pragma once
#include "coffee/models/Types.h"
namespace coffee {
class Actuators {
public:
    virtual ~Actuators() = default;
    virtual Result setHeater(float duty) = 0;
    virtual Result setPump(float duty) = 0;
    virtual void allOff() = 0;
};
class SimulatedActuators final : public Actuators {
public:
    // Simulação inerte: nunca chama GPIO/PWM e recusa qualquer acionamento.
    Result setHeater(float /*duty*/) override { return Result::NotImplemented; }
    Result setPump(float /*duty*/) override { return Result::NotImplemented; }
    void allOff() override {}
};
// TODO: drivers reais só após validar polaridades e proteções independentes.
}

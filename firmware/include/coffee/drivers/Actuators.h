#pragma once
#include "coffee/drivers/Gpio.h"
#include "coffee/models/Types.h"

namespace coffee {

// Saídas normalizadas (duty 0..1). allOff() prevalece sobre qualquer comando e
// desarma o driver: novos comandos não nulos exigem arm() explícito.
class Actuators {
public:
    virtual ~Actuators() = default;
    // Invalid: duty não finito ou fora de 0..1. Unsafe: driver desarmado.
    virtual Result setHeater(float duty) = 0;
    virtual Result setPump(float duty) = 0;
    virtual void allOff() = 0;
    // Habilita comandos não nulos. Chamado somente após a pré-verificação.
    virtual Result arm() { return Result::NotImplemented; }
    // Avança a modulação das saídas; sem espera.
    virtual void tick(uint32_t /*nowMs*/) {}
};

class SimulatedActuators final : public Actuators {
public:
    // Simulação inerte: nunca chama GPIO/PWM e recusa qualquer acionamento.
    Result setHeater(float /*duty*/) override { return Result::NotImplemented; }
    Result setPump(float /*duty*/) override { return Result::NotImplemented; }
    void allOff() override {}
};

// Modulação por proporção de tempo (janela fixa) adequada a SSR/relé de
// aquecedor e, provisoriamente, a MOSFET de bomba. Sem espera ativa.
class TimeProportionalOutput {
public:
    explicit TimeProportionalOutput(uint32_t windowMs = 1000, uint32_t minOnMs = 0)
        : windowMs_(windowMs ? windowMs : 1), minOnMs_(minOnMs) {}
    void setDuty(float duty) { duty_ = duty; }
    float duty() const { return duty_; }
    void stop() { duty_ = 0; started_ = false; }
    // Nível lógico ativo esperado no instante nowMs.
    bool active(uint32_t nowMs);

private:
    uint32_t windowMs_;
    uint32_t minOnMs_;
    float duty_ = 0;
    bool started_ = false;
    uint32_t windowStartMs_ = 0;
    uint32_t onMs_ = 0;
};

struct ActuatorConfig {
    // Polaridades a confirmar no esquema (#3/#5). activeHigh=true: nível alto liga.
    bool heaterActiveHigh = true;
    bool pumpActiveHigh = true;
    float maxHeaterDuty = 1.0f;  // limita comandos acima deste valor
    float maxPumpDuty = 1.0f;
    uint32_t heaterWindowMs = 1000;
    uint32_t pumpWindowMs = 100;
    uint32_t heaterMinOnMs = 20;
};

// Driver real (issue #21). Só é instanciado com pinos atribuídos e com
// COFFEE_ENABLE_ACTUATORS definido (ver main.cpp). begin() força as saídas para
// o nível inativo; a segurança elétrica no boot/reset depende dos resistores de
// polarização definidos no hardware.
class GpioActuators final : public Actuators, public PumpDutySource {
public:
    GpioActuators(DigitalOutput& heater, DigitalOutput& pump, const ActuatorConfig& config);
    // Bomba por PWM de hardware (MOSFET): o duty é aplicado diretamente.
    GpioActuators(DigitalOutput& heater, PwmChannel& pumpPwm, const ActuatorConfig& config);
    void begin();
    Result setHeater(float duty) override;
    Result setPump(float duty) override;
    void allOff() override;
    Result arm() override;
    void tick(uint32_t nowMs) override;
    bool armed() const { return armed_; }
    float heaterDuty() const { return heater_.duty(); }
    float pumpDuty() const { return pump_.duty(); }
    // Duty efetivamente aplicado à bomba (0 quando desarmado).
    float appliedPumpDuty() const override { return armed_ ? pump_.duty() : 0.0f; }

private:
    Result command(TimeProportionalOutput& output, float duty, float maxDuty);
    void apply(uint32_t nowMs);
    void writePump(bool active);
    DigitalOutput& heaterPin_;
    DigitalOutput* pumpPin_ = nullptr;
    PwmChannel* pumpPwm_ = nullptr;
    ActuatorConfig config_;
    TimeProportionalOutput heater_;
    TimeProportionalOutput pump_;
    bool armed_ = false;
};

} // namespace coffee

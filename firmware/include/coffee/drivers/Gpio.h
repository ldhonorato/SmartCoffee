#pragma once
#include <cstdint>

namespace coffee {

// Fronteiras mínimas de E/S digital. Recebem/entregam o nível ELÉTRICO; a
// polaridade lógica é tratada por quem usa (ver BoardConfig/ActuatorConfig).
class DigitalInput {
public:
    virtual ~DigitalInput() {}
    virtual bool read() = 0;
};

class DigitalOutput {
public:
    virtual ~DigitalOutput() {}
    virtual void write(bool level) = 0;
};

// Saída PWM normalizada (0..1), já com a polaridade resolvida pelo adaptador.
class PwmChannel {
public:
    virtual ~PwmChannel() {}
    virtual void setDuty(float duty) = 0;
};

// Fonte do duty efetivamente aplicado à bomba (para estimar vazão sem sensor).
class PumpDutySource {
public:
    virtual ~PumpDutySource() {}
    virtual float appliedPumpDuty() const = 0;
};

// Contador monotônico de pulsos (interrupção no ESP32). Pode dar a volta em 2^32.
class PulseSource {
public:
    virtual ~PulseSource() {}
    virtual uint32_t count() = 0;
};

// Filtro de ruído/bounce sem espera: o estado estável só muda após `stableMs`
// sem variação. Diferenças de tempo sem sinal suportam overflow de millis().
class Debouncer {
public:
    explicit Debouncer(uint32_t stableMs = 50) : stableMs_(stableMs) {}
    // Retorna o estado estável após processar a amostra bruta.
    bool update(bool raw, uint32_t nowMs) {
        if (!initialized_) {
            initialized_ = true;
            candidate_ = raw;
            candidateSinceMs_ = nowMs;
            return stable_;
        }
        if (raw != candidate_) {
            candidate_ = raw;
            candidateSinceMs_ = nowMs;
        } else if (raw != stable_ || !settled_) {
            if (static_cast<uint32_t>(nowMs - candidateSinceMs_) >= stableMs_) {
                stable_ = raw;
                settled_ = true;
            }
        }
        return stable_;
    }
    bool stable() const { return stable_; }
    // false até observar o primeiro estado estável (leitura ainda não confiável).
    bool settled() const { return settled_; }

private:
    uint32_t stableMs_;
    bool initialized_ = false;
    bool settled_ = false;
    bool stable_ = false;
    bool candidate_ = false;
    uint32_t candidateSinceMs_ = 0;
};

} // namespace coffee

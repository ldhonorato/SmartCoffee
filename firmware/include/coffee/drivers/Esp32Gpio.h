#pragma once
#include "coffee/drivers/Gpio.h"

#if defined(ARDUINO_ARCH_ESP32)
#include <Arduino.h>
#include <atomic>

namespace coffee {
// Adaptadores GPIO do ESP32. Nunca construir com kUnassignedPin (-1); o main
// só os cria após validar a pinagem com boardOutputPinAllowed/boardInputPinAllowed.
class Esp32DigitalOutput final : public DigitalOutput {
public:
    Esp32DigitalOutput(int pin, bool initialLevel) : pin_(pin) {
        // Escreve o nível antes de habilitar a saída para evitar pulso no boot.
        digitalWrite(pin_, initialLevel ? HIGH : LOW);
        pinMode(pin_, OUTPUT);
        digitalWrite(pin_, initialLevel ? HIGH : LOW);
    }
    void write(bool level) override { digitalWrite(pin_, level ? HIGH : LOW); }
private:
    int pin_;
};

class Esp32DigitalInput final : public DigitalInput {
public:
    Esp32DigitalInput(int pin, uint8_t mode) : pin_(pin) { pinMode(pin_, mode); }
    bool read() override { return digitalRead(pin_) == HIGH; }
private:
    int pin_;
};

// PWM de hardware (LEDC) para bomba com MOSFET. 1 kHz, 10 bits, como o
// analogWrite do core 2.x usado na calibração. Nível inativo escrito antes.
class Esp32LedcPwm final : public PwmChannel {
public:
    Esp32LedcPwm(int pin, uint8_t channel, bool activeHigh, uint32_t frequencyHz = 1000)
        : channel_(channel), activeHigh_(activeHigh) {
        digitalWrite(pin, activeHigh ? LOW : HIGH);
        pinMode(pin, OUTPUT);
        ledcSetup(channel_, frequencyHz, kBits);
        ledcAttachPin(pin, channel_);
        setDuty(0);
    }
    void setDuty(float duty) override {
        if (!(duty > 0)) duty = 0;
        if (duty > 1) duty = 1;
        uint32_t value = static_cast<uint32_t>(duty * kMax + 0.5f);
        if (!activeHigh_) value = kMax - value;
        ledcWrite(channel_, value);
    }
private:
    static const uint8_t kBits = 10;
    static const uint32_t kMax = (1u << kBits) - 1;
    uint8_t channel_;
    bool activeHigh_;
};

// Contador de pulsos por interrupção (sensor de vazão tipo Hall). A ISR só
// incrementa um contador atômico; a conversão ocorre fora da interrupção.
class Esp32PulseCounter final : public PulseSource {
public:
    Esp32PulseCounter(int pin, uint8_t mode, int edge) : pin_(pin) {
        pinMode(pin_, mode);
        attachInterruptArg(digitalPinToInterrupt(pin_), &Esp32PulseCounter::isr, this, edge);
    }
    ~Esp32PulseCounter() override { detachInterrupt(digitalPinToInterrupt(pin_)); }
    uint32_t count() override { return count_.load(std::memory_order_relaxed); }
private:
    static void IRAM_ATTR isr(void* arg) {
        static_cast<Esp32PulseCounter*>(arg)->count_.fetch_add(1, std::memory_order_relaxed);
    }
    int pin_;
    std::atomic<uint32_t> count_{0};
};
} // namespace coffee
#endif

#pragma once
#include "coffee/drivers/Sensors.h"

#if defined(ARDUINO_ARCH_ESP32)
#include <DallasTemperature.h>
#include <OneWire.h>

namespace coffee {
// Sonda DS18B20 (OneWire) sem espera: dispara a conversão e lê o resultado
// depois de conversionMs. Falha de comunicação ou -127 °C = sem leitura; 85 °C
// (valor de power-on) é rejeitado pelo TemperatureChannel (rejectSentinels).
class Esp32Ds18b20Probe final : public TemperatureProbe {
public:
    explicit Esp32Ds18b20Probe(int pin, uint32_t conversionMs = 750)
        : wire_(pin), sensors_(&wire_), conversionMs_(conversionMs) {}

    void begin() {
        sensors_.begin();
        sensors_.setResolution(12);
        sensors_.setWaitForConversion(false);
        devices_ = sensors_.getDeviceCount();
    }
    uint8_t devices() const { return devices_; }

    bool sample(uint32_t nowMs, float& celsius, uint32_t& acquiredAtMs) override {
        if (!requested_) {
            sensors_.requestTemperatures();
            requested_ = true;
            requestedAtMs_ = nowMs;
        } else if (static_cast<uint32_t>(nowMs - requestedAtMs_) >= conversionMs_) {
            const float value = sensors_.getTempCByIndex(0);
            lastOk_ = value != DEVICE_DISCONNECTED_C;
            if (lastOk_) {
                lastC_ = value;
                lastAtMs_ = nowMs;
            }
            requested_ = false;
        }
        if (!lastOk_) return false;
        celsius = lastC_;
        acquiredAtMs = lastAtMs_;
        return true;
    }

private:
    OneWire wire_;
    DallasTemperature sensors_;
    uint32_t conversionMs_;
    uint8_t devices_ = 0;
    bool requested_ = false;
    bool lastOk_ = false;
    float lastC_ = 0;
    uint32_t requestedAtMs_ = 0;
    uint32_t lastAtMs_ = 0;
};
} // namespace coffee
#endif

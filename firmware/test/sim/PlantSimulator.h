#pragma once
// Simulador determinístico de planta e relógio (issue #29). Implementa Sensors e
// Actuators sem GPIO: os testes de preparo nunca vinculam drivers reais.
#include <cmath>
#include <string>
#include <vector>
#include "coffee/drivers/Actuators.h"
#include "coffee/drivers/Sensors.h"

namespace coffee {
namespace sim {

// Relógio controlável: o teste avança o tempo, nunca espera tempo real.
struct ManualClock {
    uint32_t nowMs = 0;
    void advance(uint32_t ms) { nowMs += ms; }  // aritmética modular (overflow de millis)
};

struct PlantParameters {
    float ambientC = 25;
    float heaterPowerCPerS = 1.0f;   // aquecimento com duty 1 (°C/s)
    float lossTimeConstantS = 600;   // perda para o ambiente
    float flowAtFullDutyMlS = 10;    // vazão com duty 1
    float minPumpDuty = 0.1f;        // abaixo disso não há escoamento
    float reservoirMl = 1000;
    float lowLevelMl = 50;           // abaixo disso o sensor indica "sem água"
};

struct CommandRecord {
    uint32_t atMs;
    std::string what;   // "heater", "pump", "all_off", "arm"
    float value;
};

class PlantSimulator final : public Sensors, public Actuators {
public:
    explicit PlantSimulator(const PlantParameters& p = PlantParameters()) : p_(p), temperatureC_(p.ambientC),
        reservoirMl_(p.reservoirMl) {}

    // ---- injeção de falhas
    bool temperatureDisconnected = false;
    bool freezeTimestamp = false;     // amostra obsoleta
    bool pumpStuck = false;           // bomba comandada sem escoamento
    bool forceNoWater = false;
    bool heaterCommandFails = false;
    bool flowSensorInvalid = false;
    float temperatureOffsetC = 0;     // erro de leitura

    // ---- Actuators
    Result setHeater(float duty) override { return command("heater", duty, heaterDuty_, heaterCommandFails); }
    Result setPump(float duty) override { return command("pump", duty, pumpDuty_, false); }
    void allOff() override {
        if (armed_ || heaterDuty_ > 0 || pumpDuty_ > 0) log("all_off", 0);
        armed_ = false;
        heaterDuty_ = 0;
        pumpDuty_ = 0;
    }
    Result arm() override { armed_ = true; log("arm", 1); return Result::Ok; }

    // ---- Sensors
    SensorSnapshot read(uint32_t nowMs) override {
        SensorSnapshot s;
        s.temperatureValid = !temperatureDisconnected;
        s.temperatureC = s.temperatureValid ? temperatureC_ + temperatureOffsetC : 0;
        s.flowValid = !flowSensorInvalid;
        s.flowMlS = s.flowValid ? flowMlS_ : 0;
        s.volumeMl = dispensedMl_;
        s.waterValid = true;
        s.waterPresent = !forceNoWater && reservoirMl_ > p_.lowLevelMl;
        s.valid = s.temperatureValid && s.flowValid && s.waterValid;
        if (!freezeTimestamp) lastSampleMs_ = nowMs;
        s.sampledAtMs = lastSampleMs_;
        nowMs_ = nowMs;
        return s;
    }

    // Integra a planta por dtMs com os comandos atuais.
    void advance(uint32_t dtMs) {
        const float dt = static_cast<float>(dtMs) / 1000.0f;
        const float heating = (armed_ ? heaterDuty_ : 0) * p_.heaterPowerCPerS;
        temperatureC_ += (heating - (temperatureC_ - p_.ambientC) / p_.lossTimeConstantS) * dt;
        const float duty = armed_ ? pumpDuty_ : 0;
        flowMlS_ = (!pumpStuck && duty >= p_.minPumpDuty && reservoirMl_ > 0) ? duty * p_.flowAtFullDutyMlS : 0;
        const float moved = flowMlS_ * dt;
        dispensedMl_ += moved;
        reservoirMl_ -= moved;
        if (reservoirMl_ < 0) reservoirMl_ = 0;
    }

    float temperatureC() const { return temperatureC_; }
    void setTemperature(float c) { temperatureC_ = c; }
    float dispensedMl() const { return dispensedMl_; }
    float heaterDuty() const { return armed_ ? heaterDuty_ : 0; }
    float pumpDuty() const { return armed_ ? pumpDuty_ : 0; }
    bool armed() const { return armed_; }
    void setReservoir(float ml) { reservoirMl_ = ml; }
    const std::vector<CommandRecord>& log() const { return log_; }
    bool anyOutputOn() const { return heaterDuty() > 0 || pumpDuty() > 0; }

private:
    Result command(const char* what, float duty, float& target, bool fail) {
        if (!std::isfinite(duty) || duty < 0 || duty > 1) return Result::Invalid;
        if (duty > 0 && !armed_) return Result::Unsafe;
        if (fail) return Result::Failed;
        if (duty != target) log(what, duty);
        target = duty;
        return Result::Ok;
    }
    void log(const char* what, float value) {
        CommandRecord r;
        r.atMs = nowMs_;
        r.what = what;
        r.value = value;
        log_.push_back(r);
    }

    PlantParameters p_;
    float temperatureC_;
    float reservoirMl_;
    float dispensedMl_ = 0;
    float flowMlS_ = 0;
    float heaterDuty_ = 0, pumpDuty_ = 0;
    bool armed_ = false;
    uint32_t lastSampleMs_ = 0;
    uint32_t nowMs_ = 0;
    std::vector<CommandRecord> log_;
};

} // namespace sim
} // namespace coffee

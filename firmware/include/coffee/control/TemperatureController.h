#pragma once
#include "coffee/models/Types.h"

namespace coffee {

// Ganhos e limites do PI térmico (RF03 / issue #27). configured=false mantém a
// saída em zero: os valores dependem da caracterização da planta (#25), ver
// scripts/analyze-thermal.py para a sintonia inicial a partir dos ensaios.
struct TemperatureTuning {
    bool configured = false;
    float kp = 0;              // duty por °C
    float ki = 0;              // duty por (°C·s)
    float maxDuty = 1.0f;      // saturação da saída
    float cutoffAboveC = 1.0f; // acima de alvo + cutoff a saída é zero
    uint32_t maxDtMs = 1000;   // intervalos maiores não integram (laço atrasado)
};

// PI com anti-windup por integração condicional e saturação [0, maxDuty].
// Falha de sensor ou alvo inválido produz saída zero e Result::Failed.
class TemperatureController {
public:
    TemperatureController() {}
    explicit TemperatureController(const TemperatureTuning& tuning) : tuning_(tuning) {}
    Result update(float targetC, const SensorSnapshot& sample, uint32_t nowMs, float& duty);
    void reset();
    float integral() const { return integral_; }
    const TemperatureTuning& tuning() const { return tuning_; }

private:
    TemperatureTuning tuning_;
    float integral_ = 0;
    bool started_ = false;
    uint32_t lastMs_ = 0;
};

} // namespace coffee

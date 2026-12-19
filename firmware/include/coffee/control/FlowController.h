#pragma once
#include "coffee/models/Types.h"

namespace coffee {

// Parâmetros do controle de vazão por etapa (RF03 / issue #28). Valores vêm da
// calibração a frio (#26, scripts/calibrate-flow.py); configured=false = saída zero.
struct FlowTuning {
    bool configured = false;
    float flowAtFullDutyMlS = 0;  // feedforward: vazão medida com duty 1
    float flowInterceptMlS = 0;   // modelo linear: vazão = intercepto + (cheio - intercepto)*duty
    float kp = 0;                 // duty por (mL/s)
    float ki = 0;                 // duty por mL (erro integrado)
    float minDuty = 0;            // abaixo disso a bomba não escoa
    float maxDuty = 1.0f;
    float volumeToleranceMl = 1.0f;  // término quando faltar menos que isso
    uint32_t stallTimeoutMs = 3000;  // sem progresso com bomba acionada => NoFlow
    float minProgressMl = 1.0f;
    float timeoutFactor = 2.0f;      // prazo = volume/vazão * fator + margem
    uint32_t timeoutMarginMs = 5000;
    uint32_t maxDtMs = 1000;
};

// Controla vazão e termina por VOLUME medido (não por duração). reset() separa
// etapas: o volume da etapa é medido a partir da primeira amostra após reset.
class FlowController {
public:
    FlowController() {}
    explicit FlowController(const FlowTuning& tuning) : tuning_(tuning) {}
    // Ok: em andamento ou concluída (ver done()). Failed: estagnação/timeout/sensor,
    // ver fault(). NotImplemented: sem calibração. Em qualquer não-Ok, duty = 0.
    Result update(const Stage& stage, const SensorSnapshot& sample, uint32_t nowMs, float& duty);
    void reset();
    bool done() const { return done_; }
    Fault fault() const { return fault_; }
    float stageVolumeMl() const { return stageVolumeMl_; }
    const FlowTuning& tuning() const { return tuning_; }

private:
    FlowTuning tuning_;
    bool started_ = false;
    bool done_ = false;
    Fault fault_ = Fault::None;
    float baselineMl_ = 0;
    float stageVolumeMl_ = 0;
    float integral_ = 0;
    uint32_t startMs_ = 0;
    uint32_t lastMs_ = 0;
    uint32_t progressMarkMs_ = 0;
    float progressMarkMl_ = 0;
};

} // namespace coffee

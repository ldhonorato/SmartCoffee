#pragma once
#include "coffee/drivers/Gpio.h"
#include "coffee/models/Types.h"

namespace coffee {
class Sensors {
public:
    virtual ~Sensors() = default;
    virtual SensorSnapshot read(uint32_t nowMs) = 0;
};

class SimulatedSensors final : public Sensors {
public:
    // Fixture explícita e inerte: por padrão leitura inválida e ausência de água.
    // Para cenários dinâmicos use o simulador de planta (firmware/test/sim).
    void inject(const SensorSnapshot& sample) { sample_ = sample; }
    SensorSnapshot read(uint32_t /*nowMs*/) override { return sample_; }
private:
    SensorSnapshot sample_{};
};

// ---------------------------------------------------------------- temperatura
// Sonda concreta (a escolher em #3). sample() devolve false em falha de
// comunicação/conversão; caso contrário, °C e instante de aquisição.
class TemperatureProbe {
public:
    virtual ~TemperatureProbe() {}
    virtual bool sample(uint32_t nowMs, float& celsius, uint32_t& acquiredAtMs) = 0;
};

enum class TemperatureDiagnostic { Ok, NoData, Disconnected, OutOfRange, Stale, Implausible };

struct TemperatureChannelConfig {
    // Faixa plausível do sensor instalado (não é limite de segurança).
    float minPlausibleC = -20;
    float maxPlausibleC = 150;
    // Leituras sentinela do sensor (ex.: valores de erro do fabricante).
    float sentinelA = -127, sentinelB = 85;  // DS18B20; desativar se não aplicável
    bool rejectSentinels = false;
    uint32_t maxAgeMs = 2000;        // amostra mais antiga que isso é obsoleta
    float maxRateCPerS = 20;         // variação fisicamente implausível
};

struct TemperatureReading {
    bool valid = false;
    float celsius = 0;
    uint32_t acquiredAtMs = 0;
    TemperatureDiagnostic diagnostic = TemperatureDiagnostic::NoData;
};

// Diagnóstico independente da sonda (RF04/RF05 / issue #19): falhas nunca viram 0 °C.
class TemperatureChannel {
public:
    TemperatureChannel(TemperatureProbe& probe, const TemperatureChannelConfig& config = TemperatureChannelConfig())
        : probe_(probe), config_(config) {}
    const TemperatureReading& update(uint32_t nowMs);
    const TemperatureReading& reading() const { return reading_; }

private:
    TemperatureProbe& probe_;
    TemperatureChannelConfig config_;
    TemperatureReading reading_;
    bool haveGood_ = false;
    float lastGoodC_ = 0;
    uint32_t lastGoodAtMs_ = 0;
};

// ------------------------------------------------------------- vazão/volume
struct FlowSensorCalibration {
    bool configured = false;   // definido pela calibração (#26)
    float pulsesPerMl = 0;
    float maxPlausibleFlowMlS = 0;  // acima disso considera ruído elétrico
    uint32_t windowMs = 500;        // janela de cálculo da vazão
    uint32_t maxSilenceMs = 1000;   // sem nova janela de cálculo = obsoleto
};

// Converte pulsos em volume acumulado (mL) e vazão (mL/s). O volume é absoluto
// desde o boot; o controle de vazão usa diferenças por etapa (issue #20).
class FlowChannel {
public:
    FlowChannel(PulseSource& pulses, const FlowSensorCalibration& calibration)
        : pulses_(pulses), cal_(calibration) {}
    void update(uint32_t nowMs);
    bool valid() const { return valid_; }
    float volumeMl() const { return volumeMl_; }
    float flowMlS() const { return flowMlS_; }
    uint32_t acquiredAtMs() const { return windowStartMs_; }
    bool noiseDetected() const { return noise_; }

private:
    PulseSource& pulses_;
    FlowSensorCalibration cal_;
    bool started_ = false;
    bool valid_ = false;
    bool noise_ = false;
    uint32_t lastCount_ = 0;
    uint32_t windowStartMs_ = 0;
    uint32_t windowPulses_ = 0;
    double totalPulses_ = 0;
    float volumeMl_ = 0;
    float flowMlS_ = 0;
};

// Presença de água por chave de nível digital com polaridade e debounce.
// Uma chave simples não detecta fio rompido: o hardware deve escolher a
// polaridade em que circuito aberto signifique "sem água" (#3/#4).
class WaterLevelChannel {
public:
    WaterLevelChannel(DigitalInput& input, bool presentLevel, uint32_t debounceMs = 200)
        : input_(input), presentLevel_(presentLevel), debounce_(debounceMs) {}
    void update(uint32_t nowMs) { debounce_.update(input_.read() == presentLevel_, nowMs); lastMs_ = nowMs; }
    bool valid() const { return debounce_.settled(); }
    bool present() const { return debounce_.settled() && debounce_.stable(); }
    uint32_t acquiredAtMs() const { return lastMs_; }

private:
    DigitalInput& input_;
    bool presentLevel_;
    Debouncer debounce_;
    uint32_t lastMs_ = 0;
};

// Composição usada pelo firmware. O timestamp da amostra é o da aquisição mais
// antiga entre os canais, para a segurança tratar o conjunto como obsoleto.
class HardwareSensors final : public Sensors {
public:
    HardwareSensors(TemperatureChannel& temperature, FlowChannel& flow, WaterLevelChannel& water)
        : temperature_(temperature), flow_(flow), water_(water) {}
    SensorSnapshot read(uint32_t nowMs) override;

private:
    TemperatureChannel& temperature_;
    FlowChannel& flow_;
    WaterLevelChannel& water_;
};

// ------------------------------------------------- vazão estimada (sem sensor)
// Modelo linear da bomba levantado na calibração a frio (#26):
// vazão = intercepto + (vazão em duty 1 - intercepto) * duty, para duty >= mínimo.
struct PumpFlowModel {
    bool configured = false;
    float minDuty = 0;
    float interceptMlS = 0;
    float fullDutyMlS = 0;
    float flowAt(float duty) const {
        if (!configured || !(duty >= minDuty) || !(duty > 0)) return 0;
        return interceptMlS + (fullDutyMlS - interceptMlS) * duty;
    }
};

// Integra o volume a partir do duty aplicado. NÃO detecta bomba seca, travada
// ou mangueira solta: é uma estimativa (flowEstimated=true no snapshot).
class EstimatedFlowChannel {
public:
    EstimatedFlowChannel(const PumpDutySource& pump, const PumpFlowModel& model) : pump_(pump), model_(model) {}
    void update(uint32_t nowMs);
    bool valid() const { return model_.configured; }
    float volumeMl() const { return volumeMl_; }
    float flowMlS() const { return flowMlS_; }

private:
    const PumpDutySource& pump_;
    PumpFlowModel model_;
    bool started_ = false;
    uint32_t lastMs_ = 0;
    double volumeMl_ = 0;
    float flowMlS_ = 0;
};

// Protótipo sem sensores de nível e de vazão: temperatura real + vazão estimada.
// A presença de água fica "não monitorada" (waterValid=false); o supervisor só
// aceita isso com SafetyLimits.requireWaterSensor=false.
class EstimatedSensors final : public Sensors {
public:
    EstimatedSensors(TemperatureChannel& temperature, EstimatedFlowChannel& flow)
        : temperature_(temperature), flow_(flow) {}
    SensorSnapshot read(uint32_t nowMs) override;

private:
    TemperatureChannel& temperature_;
    EstimatedFlowChannel& flow_;
};

const char* temperatureDiagnosticName(TemperatureDiagnostic diagnostic);
} // namespace coffee

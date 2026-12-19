#include "coffee/drivers/Sensors.h"

#include <cmath>

namespace coffee {

const char* temperatureDiagnosticName(TemperatureDiagnostic diagnostic) {
    switch (diagnostic) {
        case TemperatureDiagnostic::Ok: return "ok";
        case TemperatureDiagnostic::NoData: return "no_data";
        case TemperatureDiagnostic::Disconnected: return "disconnected";
        case TemperatureDiagnostic::OutOfRange: return "out_of_range";
        case TemperatureDiagnostic::Stale: return "stale";
        case TemperatureDiagnostic::Implausible: return "implausible";
    }
    return "unknown";
}

const TemperatureReading& TemperatureChannel::update(uint32_t nowMs) {
    float celsius = 0;
    uint32_t acquiredAt = nowMs;
    TemperatureDiagnostic diagnostic = TemperatureDiagnostic::Ok;

    if (!probe_.sample(nowMs, celsius, acquiredAt)) {
        diagnostic = TemperatureDiagnostic::Disconnected;
    } else if (!std::isfinite(celsius) || celsius < config_.minPlausibleC || celsius > config_.maxPlausibleC ||
               (config_.rejectSentinels && (celsius == config_.sentinelA || celsius == config_.sentinelB))) {
        diagnostic = TemperatureDiagnostic::OutOfRange;
    } else if (static_cast<uint32_t>(nowMs - acquiredAt) > config_.maxAgeMs) {
        diagnostic = TemperatureDiagnostic::Stale;
    } else if (haveGood_ && acquiredAt != lastGoodAtMs_) {
        const uint32_t dtMs = static_cast<uint32_t>(acquiredAt - lastGoodAtMs_);
        if (dtMs < 0x80000000u && dtMs > 0 &&
            std::fabs(celsius - lastGoodC_) * 1000.0f / static_cast<float>(dtMs) > config_.maxRateCPerS)
            diagnostic = TemperatureDiagnostic::Implausible;
    }

    if (diagnostic == TemperatureDiagnostic::Ok) {
        haveGood_ = true;
        lastGoodC_ = celsius;
        lastGoodAtMs_ = acquiredAt;
        reading_.valid = true;
        reading_.celsius = celsius;
        reading_.acquiredAtMs = acquiredAt;
        reading_.diagnostic = diagnostic;
        return reading_;
    }

    // Uma falha isolada mantém a última leitura boa enquanto ela não for obsoleta,
    // sempre com o timestamp ORIGINAL de aquisição; depois a leitura fica inválida.
    if (haveGood_ && static_cast<uint32_t>(nowMs - lastGoodAtMs_) <= config_.maxAgeMs) {
        reading_.valid = true;
        reading_.celsius = lastGoodC_;
        reading_.acquiredAtMs = lastGoodAtMs_;
    } else {
        reading_.valid = false;
        reading_.celsius = 0;
        reading_.acquiredAtMs = haveGood_ ? lastGoodAtMs_ : acquiredAt;
        if (diagnostic == TemperatureDiagnostic::Implausible) haveGood_ = false;  // reaprende a referência
    }
    reading_.diagnostic = diagnostic;
    return reading_;
}

void FlowChannel::update(uint32_t nowMs) {
    if (!cal_.configured || !(cal_.pulsesPerMl > 0) || cal_.windowMs == 0) {
        valid_ = false;
        return;
    }
    const uint32_t count = pulses_.count();
    if (!started_) {
        started_ = true;
        lastCount_ = count;
        windowStartMs_ = nowMs;
        windowPulses_ = 0;
        return;
    }
    const uint32_t delta = count - lastCount_;  // aritmética modular: suporta volta do contador
    lastCount_ = count;
    windowPulses_ += delta;
    totalPulses_ += delta;
    volumeMl_ = static_cast<float>(totalPulses_ / cal_.pulsesPerMl);

    const uint32_t elapsed = nowMs - windowStartMs_;
    if (elapsed >= cal_.windowMs) {
        const float flow = static_cast<float>(windowPulses_) / cal_.pulsesPerMl * 1000.0f / static_cast<float>(elapsed);
        noise_ = cal_.maxPlausibleFlowMlS > 0 && flow > cal_.maxPlausibleFlowMlS;
        flowMlS_ = noise_ ? 0 : flow;
        valid_ = !noise_ && elapsed <= cal_.maxSilenceMs + cal_.windowMs;
        windowStartMs_ = nowMs;
        windowPulses_ = 0;
    }
}

SensorSnapshot HardwareSensors::read(uint32_t nowMs) {
    const TemperatureReading& temperature = temperature_.update(nowMs);
    flow_.update(nowMs);
    water_.update(nowMs);

    SensorSnapshot snapshot;
    snapshot.temperatureValid = temperature.valid;
    snapshot.temperatureC = temperature.valid ? temperature.celsius : 0;
    snapshot.flowValid = flow_.valid();
    snapshot.flowMlS = flow_.valid() ? flow_.flowMlS() : 0;
    snapshot.volumeMl = flow_.volumeMl();
    snapshot.waterValid = water_.valid();
    snapshot.waterPresent = water_.present();
    snapshot.valid = snapshot.temperatureValid && snapshot.flowValid && snapshot.waterValid;

    // Timestamp mais antigo (diferenças relativas a nowMs para suportar overflow).
    uint32_t oldestAge = static_cast<uint32_t>(nowMs - temperature.acquiredAtMs);
    const uint32_t flowAge = static_cast<uint32_t>(nowMs - flow_.acquiredAtMs());
    const uint32_t waterAge = static_cast<uint32_t>(nowMs - water_.acquiredAtMs());
    if (flowAge > oldestAge) oldestAge = flowAge;
    if (waterAge > oldestAge) oldestAge = waterAge;
    snapshot.sampledAtMs = nowMs - oldestAge;
    return snapshot;
}

void EstimatedFlowChannel::update(uint32_t nowMs) {
    const float flow = model_.flowAt(pump_.appliedPumpDuty());
    if (started_) {
        uint32_t dtMs = nowMs - lastMs_;
        if (dtMs > 1000) dtMs = 1000;  // laço atrasado: limita a extrapolação
        volumeMl_ += static_cast<double>(flowMlS_) * dtMs / 1000.0;
    }
    started_ = true;
    lastMs_ = nowMs;
    flowMlS_ = flow;
}

SensorSnapshot EstimatedSensors::read(uint32_t nowMs) {
    const TemperatureReading& temperature = temperature_.update(nowMs);
    flow_.update(nowMs);
    SensorSnapshot snapshot;
    snapshot.temperatureValid = temperature.valid;
    snapshot.temperatureC = temperature.valid ? temperature.celsius : 0;
    snapshot.flowValid = flow_.valid();
    snapshot.flowEstimated = true;
    snapshot.flowMlS = flow_.flowMlS();
    snapshot.volumeMl = flow_.volumeMl();
    snapshot.waterValid = false;    // sem sensor de nível
    snapshot.waterPresent = false;
    snapshot.valid = snapshot.temperatureValid && snapshot.flowValid;
    snapshot.sampledAtMs = temperature.acquiredAtMs;
    return snapshot;
}

} // namespace coffee

#pragma once
#include "coffee/models/Types.h"
namespace coffee {
class Sensors {
public:
    virtual ~Sensors() = default;
    virtual SensorSnapshot read(uint32_t nowMs) = 0;
};
class SimulatedSensors final : public Sensors {
public:
    // Fixture explícita: por padrão leitura inválida e ausência de água.
    void inject(const SensorSnapshot& sample) { sample_ = sample; }
    SensorSnapshot read(uint32_t /*nowMs*/) override { return sample_; }
private:
    SensorSnapshot sample_{};
};
// TODO: drivers de temperatura, vazão e nível; preservar timestamp da medição real.
}

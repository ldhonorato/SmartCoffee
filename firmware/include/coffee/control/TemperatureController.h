#pragma once
#include "coffee/models/Types.h"
namespace coffee {
// TODO: RF03: caracterizar planta antes de escolher controle; saída normalizada 0..1, inicialmente zero.
class TemperatureController {
public:
    Result update(float /*targetC*/, const SensorSnapshot& /*sample*/, uint32_t /*nowMs*/, float& duty) {
        duty = 0;
        return Result::NotImplemented;
    }
    void reset() {}
};
}

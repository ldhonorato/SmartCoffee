#pragma once
#include "coffee/models/Types.h"
namespace coffee {
// TODO: RF03: calibrar volume e vazão; controlar volume por etapa, não apenas duração.
class FlowController {
public:
    Result update(const Stage& /*stage*/, const SensorSnapshot& /*sample*/, uint32_t /*nowMs*/, float& duty) {
        duty = 0;
        return Result::NotImplemented;
    }
    void reset() {}
};
}

#pragma once
#include "coffee/models/Types.h"
namespace coffee {
// TODO: RF05: monitorar limites, dados obsoletos, falhas e timeout; bloqueado até implementar e testar.
class SafetyController {
public:
    Result evaluate(const SensorSnapshot& /*sample*/, uint32_t /*nowMs*/) const { return Result::Unsafe; }
};
}

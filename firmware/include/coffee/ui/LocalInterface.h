#pragma once
#include "coffee/models/Types.h"
namespace coffee {
// TODO: RF01/RF04: definir botões e indicadores com hardware; debounce e reset físico sem delay.
class LocalInterface {
public:
    Result begin() { return Result::NotImplemented; }
    void tick(uint32_t /*nowMs*/) {}
};
}

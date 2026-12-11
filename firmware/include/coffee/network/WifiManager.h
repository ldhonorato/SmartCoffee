#pragma once
#include "coffee/models/Types.h"
namespace coffee {
// TODO: RF01: AP protegido, descoberta e reconexão sem espera bloqueante; definir contrato dos resultados de scan.
class WifiManager {
public:
    Result begin() { return Result::NotImplemented; }
    Result scan() { return Result::NotImplemented; }
    Result connect(const NetworkConfig& /*config*/) { return Result::NotImplemented; }
    void tick(uint32_t /*nowMs*/) {}
};
}

#pragma once
#include "coffee/models/Types.h"
namespace coffee {
// TODO: RF01–RF04: servir LittleFS e API proposta em docs/interfaces.md; validar entrada e autorização.
class WebServer {
public:
    Result begin() { return Result::NotImplemented; }
    void tick(uint32_t /*nowMs*/) {}
};
}

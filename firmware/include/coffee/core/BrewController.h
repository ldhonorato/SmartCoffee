#pragma once
#include "coffee/models/Types.h"
namespace coffee {
// TODO: RF03: implementar máquina explícita; injetar sensores/controle/segurança; recusar início enquanto incompleta.
class BrewController {
public:
    Result start(const Recipe& /*recipe*/) { return Result::NotImplemented; }
    Result cancel() { return Result::NotImplemented; }
    Result acknowledge() { return Result::NotImplemented; }
    void tick(uint32_t /*nowMs*/) {}
    const Status& status() const { return status_; }
private:
    Status status_{};
};
}

#pragma once
#include "coffee/models/Types.h"
namespace coffee {
// TODO: RF01: implementar Preferences; erros explícitos; reset não apaga receitas.
class ConfigStore {
public:
    Result load(NetworkConfig& /*out*/) { return Result::NotImplemented; }
    Result save(const NetworkConfig& /*config*/) { return Result::NotImplemented; }
    Result resetNetwork() { return Result::NotImplemented; }
};
}

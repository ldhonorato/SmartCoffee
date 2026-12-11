#pragma once
#include "coffee/models/Types.h"
namespace coffee {
// TODO: RF02: validar antes de persistir; schema versionado e recuperação de gravação interrompida.
class RecipeManager {
public:
    Result validate(const Recipe& /*recipe*/, const RecipeLimits& /*limits*/) const { return Result::NotImplemented; }
    Result save(const Recipe& /*recipe*/) { return Result::NotImplemented; }
    Result load(const std::string& /*id*/, Recipe& /*out*/) const { return Result::NotImplemented; }
    Result remove(const std::string& /*id*/) { return Result::NotImplemented; }
    Result list(std::string* /*ids*/, std::size_t /*capacity*/, std::size_t& count) const {
        count = 0;
        return Result::NotImplemented;
    }
    Result select(const std::string& /*id*/) { return Result::NotImplemented; }
};
}

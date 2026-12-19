#pragma once
#include "coffee/services/RecipeManager.h"

#if defined(ARDUINO_ARCH_ESP32)
namespace coffee {
// Armazenamento de receitas no LittleFS (já montado pelo WebServer/main).
class LittleFsRecipeStorage final : public RecipeStorage {
public:
    Result read(const char* path, std::string& out, std::size_t maxBytes) override;
    Result write(const char* path, const std::string& data) override;
    Result rename(const char* from, const char* to) override;
    Result remove(const char* path) override;
};
} // namespace coffee
#endif

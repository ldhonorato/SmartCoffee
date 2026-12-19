#pragma once
#include "coffee/services/ConfigStore.h"

#if defined(ARDUINO_ARCH_ESP32)
#include <Preferences.h>

namespace coffee {
// Backend NVS via Preferences. Abre o namespace sob demanda e nunca registra valores.
class Esp32Preferences final : public NvsBackend {
public:
    explicit Esp32Preferences(const char* ns = ConfigStore::kNamespace) : ns_(ns) {}
    Result getString(const char* key, std::string& out) override;
    Result putString(const char* key, const std::string& value) override;
    Result remove(const char* key) override;

private:
    bool open();
    const char* ns_;
    Preferences prefs_;
    bool opened_ = false;
};
} // namespace coffee
#endif

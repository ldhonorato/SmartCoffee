#include "coffee/services/Esp32Preferences.h"

#if defined(ARDUINO_ARCH_ESP32)
namespace coffee {

bool Esp32Preferences::open() {
    if (!opened_) opened_ = prefs_.begin(ns_, false);
    return opened_;
}

Result Esp32Preferences::getString(const char* key, std::string& out) {
    out.clear();
    if (!open()) return Result::Failed;
    if (!prefs_.isKey(key)) return Result::NotFound;
    const String value = prefs_.getString(key, String());
    out.assign(value.c_str(), value.length());
    return Result::Ok;
}

Result Esp32Preferences::putString(const char* key, const std::string& value) {
    if (!open()) return Result::Failed;
    // putString devolve o número de bytes; 0 é ambíguo para string vazia.
    const size_t written = prefs_.putString(key, value.c_str());
    if (written != value.size()) return Result::Failed;
    if (value.empty() && !prefs_.isKey(key)) return Result::Failed;
    return Result::Ok;
}

Result Esp32Preferences::remove(const char* key) {
    if (!open()) return Result::Failed;
    if (!prefs_.isKey(key)) return Result::Ok;
    return prefs_.remove(key) ? Result::Ok : Result::Failed;
}

} // namespace coffee
#endif

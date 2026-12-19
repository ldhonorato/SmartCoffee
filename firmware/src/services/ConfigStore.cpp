#include "coffee/services/ConfigStore.h"

#include <cstdio>
#include "coffee/util/Json.h"

namespace coffee {

const char* const ConfigStore::kNamespace = "coffee-net";

namespace {
const char* const kKeyVersion = "ver";
const char* const kKeySsid = "ssid";
const char* const kKeyPassword = "pass";
const char* const kKeyCrc = "crc";
const char* const kVersion = "1";
const char* const kKeySeeded = "seeded";

std::string checksum(const NetworkConfig& config) {
    std::string payload = "v1";
    payload.push_back('\0');
    payload += config.ssid;
    payload.push_back('\0');
    payload += config.password;
    char hex[9];
    std::snprintf(hex, sizeof(hex), "%08lx", static_cast<unsigned long>(crc32(payload)));
    return hex;
}

void wipe(std::string& value) {
    for (std::size_t i = 0; i < value.size(); ++i) value[i] = 0;
    value.clear();
}
} // namespace

bool ConfigStore::validNetworkConfig(const NetworkConfig& config) {
    if (config.ssid.empty() || config.ssid.size() > 32) return false;
    if (!config.password.empty() && (config.password.size() < 8 || config.password.size() > 63)) return false;
    return true;
}

Result ConfigStore::load(NetworkConfig& out) {
    out = NetworkConfig();
    std::string version, crc;
    NetworkConfig candidate;

    Result result = nvs_.getString(kKeySsid, candidate.ssid);
    if (result == Result::NotFound) {
        // Sem SSID: boot limpo, exceto se restarem chaves de uma gravação parcial.
        std::string leftover;
        if (nvs_.getString(kKeyCrc, leftover) == Result::Ok) return Result::Failed;
        return Result::NotFound;
    }
    if (result != Result::Ok) return Result::Failed;
    if (nvs_.getString(kKeyPassword, candidate.password) != Result::Ok ||
        nvs_.getString(kKeyVersion, version) != Result::Ok ||
        nvs_.getString(kKeyCrc, crc) != Result::Ok ||
        version != kVersion || crc != checksum(candidate) ||
        !validNetworkConfig(candidate)) {
        wipe(candidate.password);
        return Result::Failed;
    }
    out = candidate;
    wipe(candidate.password);
    return Result::Ok;
}

Result ConfigStore::save(const NetworkConfig& config) {
    if (!validNetworkConfig(config)) return Result::Invalid;
    // Invalida o registro antes de alterá-lo; o CRC final confirma a gravação completa.
    if (nvs_.remove(kKeyCrc) != Result::Ok) return Result::Failed;
    if (nvs_.putString(kKeyVersion, kVersion) != Result::Ok ||
        nvs_.putString(kKeySsid, config.ssid) != Result::Ok ||
        nvs_.putString(kKeyPassword, config.password) != Result::Ok ||
        nvs_.putString(kKeyCrc, checksum(config)) != Result::Ok)
        return Result::Failed;
    return Result::Ok;
}

bool ConfigStore::initialNetworkUsed() {
    std::string value;
    // Em erro de leitura, assume usada: nunca reconectar sem intenção.
    return nvs_.getString(kKeySeeded, value) != Result::NotFound;
}

Result ConfigStore::markInitialNetworkUsed() { return nvs_.putString(kKeySeeded, "1"); }

Result ConfigStore::resetNetwork() {
    // CRC primeiro: se a energia cair no meio, o resto é tratado como corrompido.
    const char* keys[] = {kKeyCrc, kKeyPassword, kKeySsid, kKeyVersion};
    Result result = Result::Ok;
    for (std::size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i)
        if (nvs_.remove(keys[i]) != Result::Ok) result = Result::Failed;
    return result;
}

} // namespace coffee

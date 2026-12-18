#include "coffee/services/LittleFsRecipeStorage.h"

#if defined(ARDUINO_ARCH_ESP32)
#include <LittleFS.h>

namespace coffee {

Result LittleFsRecipeStorage::read(const char* path, std::string& out, std::size_t maxBytes) {
    out.clear();
    if (!LittleFS.exists(path)) return Result::NotFound;
    File file = LittleFS.open(path, "r");
    if (!file) return Result::Failed;
    const std::size_t size = file.size();
    if (size > maxBytes) {
        file.close();
        return Result::Failed;
    }
    out.resize(size);
    const std::size_t got = size ? file.read(reinterpret_cast<uint8_t*>(&out[0]), size) : 0;
    file.close();
    if (got != size) {
        out.clear();
        return Result::Failed;
    }
    return Result::Ok;
}

Result LittleFsRecipeStorage::write(const char* path, const std::string& data) {
    File file = LittleFS.open(path, "w");
    if (!file) return Result::Failed;
    const std::size_t written = data.empty() ? 0 :
        file.write(reinterpret_cast<const uint8_t*>(data.data()), data.size());
    file.flush();
    file.close();
    return written == data.size() ? Result::Ok : Result::Failed;
}

Result LittleFsRecipeStorage::rename(const char* from, const char* to) {
    if (LittleFS.exists(to) && !LittleFS.remove(to)) return Result::Failed;
    return LittleFS.rename(from, to) ? Result::Ok : Result::Failed;
}

Result LittleFsRecipeStorage::remove(const char* path) {
    if (!LittleFS.exists(path)) return Result::Ok;
    return LittleFS.remove(path) ? Result::Ok : Result::Failed;
}

} // namespace coffee
#endif

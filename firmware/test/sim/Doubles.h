#pragma once
// Doubles de armazenamento para testes de host (issue #29). Sem GPIO/flash real.
#include <map>
#include <string>
#include "coffee/services/ConfigStore.h"
#include "coffee/services/RecipeManager.h"

namespace coffee {
namespace sim {

// NVS em memória com injeção de falhas. Conta escritas para simular queda de
// energia: após `failAfterWrites` operações, todas as gravações falham.
class MemoryNvs final : public NvsBackend {
public:
    std::map<std::string, std::string> values;
    bool unavailable = false;
    int failAfterWrites = -1;
    int writes = 0;

    Result getString(const char* key, std::string& out) override {
        out.clear();
        if (unavailable) return Result::Failed;
        std::map<std::string, std::string>::const_iterator it = values.find(key);
        if (it == values.end()) return Result::NotFound;
        out = it->second;
        return Result::Ok;
    }
    Result putString(const char* key, const std::string& value) override {
        if (unavailable || !allowWrite()) return Result::Failed;
        values[key] = value;
        return Result::Ok;
    }
    Result remove(const char* key) override {
        if (unavailable || !allowWrite()) return Result::Failed;
        values.erase(key);
        return Result::Ok;
    }

private:
    bool allowWrite() {
        if (failAfterWrites >= 0 && writes >= failAfterWrites) return false;
        ++writes;
        return true;
    }
};

// Sistema de arquivos em memória. `truncateNextWrite` grava só parte dos bytes
// (escrita interrompida) e devolve Failed; `failAfterOps` corta a energia.
class MemoryFs final : public RecipeStorage {
public:
    std::map<std::string, std::string> files;
    bool truncateNextWrite = false;
    int failAfterOps = -1;
    int ops = 0;

    Result read(const char* path, std::string& out, std::size_t maxBytes) override {
        out.clear();
        std::map<std::string, std::string>::const_iterator it = files.find(path);
        if (it == files.end()) return Result::NotFound;
        if (it->second.size() > maxBytes) return Result::Failed;
        out = it->second;
        return Result::Ok;
    }
    Result write(const char* path, const std::string& data) override {
        if (!allow()) return Result::Failed;
        if (truncateNextWrite) {
            truncateNextWrite = false;
            files[path] = data.substr(0, data.size() / 2);
            return Result::Failed;
        }
        files[path] = data;
        return Result::Ok;
    }
    Result rename(const char* from, const char* to) override {
        if (!allow()) return Result::Failed;
        std::map<std::string, std::string>::iterator it = files.find(from);
        if (it == files.end()) return Result::NotFound;
        files[to] = it->second;
        files.erase(from);
        return Result::Ok;
    }
    Result remove(const char* path) override {
        if (!allow()) return Result::Failed;
        files.erase(path);
        return Result::Ok;
    }

private:
    bool allow() {
        if (failAfterOps >= 0 && ops >= failAfterOps) return false;
        ++ops;
        return true;
    }
};

} // namespace sim
} // namespace coffee

#pragma once
#include <string>
#include <vector>
#include "coffee/models/Types.h"
#include "coffee/services/RecipeCodec.h"

namespace coffee {

// Fronteira com o sistema de arquivos (LittleFS no ESP32, memória nos testes).
class RecipeStorage {
public:
    virtual ~RecipeStorage() {}
    // Ok, NotFound ou Failed. maxBytes limita a leitura (arquivo maior = Failed).
    virtual Result read(const char* path, std::string& out, std::size_t maxBytes) = 0;
    virtual Result write(const char* path, const std::string& data) = 0;
    // Substitui o destino se existir.
    virtual Result rename(const char* from, const char* to) = 0;
    // Ok também se o arquivo não existir.
    virtual Result remove(const char* path) = 0;
};

// Consulta da receita em execução; implementada pelo BrewController.
class RecipeUsage {
public:
    virtual ~RecipeUsage() {}
    virtual bool recipeInUse(const std::string& id) const = 0;
};

// Catálogo persistente (RF02 / issues #15 e #16).
//
// Esquema v1: arquivo "/recipes.json" com cabeçalho "coffee-recipes v1 <crc32>\n"
// seguido do corpo JSON {"selected":<id|null>,"recipes":[<receita>...]}.
// Gravação atômica: escreve "/recipes.tmp", move o atual para "/recipes.bak" e
// renomeia o temporário. Na carga tenta atual -> temporário -> backup; um arquivo
// com CRC/esquema inválido nunca é usado. Toda escrita passa por validateRecipe.
class RecipeManager {
public:
    enum class LoadStatus { NotLoaded, Empty, Loaded, Recovered, Corrupt };
    static const char* const kPath;
    static const char* const kTempPath;
    static const char* const kBackupPath;
    static const std::size_t kMaxFileBytes = 8192;

    RecipeManager(RecipeStorage& storage, const RecipeLimits& limits);

    // Ok: catálogo carregado (talvez vazio ou recuperado). Failed: nenhuma cópia
    // íntegra; o catálogo fica vazio e a próxima gravação substitui os arquivos.
    Result begin();
    LoadStatus loadStatus() const { return loadStatus_; }
    void setUsage(const RecipeUsage* usage) { usage_ = usage; }
    const RecipeLimits& limits() const { return limits_; }

    Result validate(const Recipe& recipe, const RecipeLimits& limits, ValidationError* error = nullptr) const {
        return validateRecipe(recipe, limits, error);
    }
    // Invalid (erro preenchido), Conflict (id existente), NoSpace, Failed (flash).
    Result create(const Recipe& recipe, ValidationError* error = nullptr);
    // Invalid, NotFound, Conflict (receita em uso), Failed.
    Result update(const Recipe& recipe, ValidationError* error = nullptr);
    // create ou update conforme existência.
    Result save(const Recipe& recipe, ValidationError* error = nullptr);
    Result load(const std::string& id, Recipe& out) const;
    // NotFound, Conflict (em uso), Failed. Remover a selecionada limpa a seleção.
    Result remove(const std::string& id);
    Result list(std::string* ids, std::size_t capacity, std::size_t& count) const;
    std::size_t size() const { return recipes_.size(); }
    const Recipe& at(std::size_t index) const { return recipes_[index]; }
    Result select(const std::string& id);
    // NotFound quando não há seleção.
    Result selected(std::string& id) const;

private:
    int indexOf(const std::string& id) const;
    bool inUse(const std::string& id) const;
    Result persist(const std::vector<Recipe>& recipes, const std::string& selected);
    bool decode(const std::string& file, std::vector<Recipe>& recipes, std::string& selected) const;

    RecipeStorage& storage_;
    RecipeLimits limits_;
    const RecipeUsage* usage_ = nullptr;
    std::vector<Recipe> recipes_;
    std::string selected_;
    LoadStatus loadStatus_ = LoadStatus::NotLoaded;
};

std::string encodeRecipeCatalog(const std::vector<Recipe>& recipes, const std::string& selected);

} // namespace coffee

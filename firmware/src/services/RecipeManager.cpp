#include "coffee/services/RecipeManager.h"

#include <cstdio>
#include <cstdlib>
#include <sstream>
#include "coffee/util/Json.h"

namespace coffee {

const char* const RecipeManager::kPath = "/recipes.json";
const char* const RecipeManager::kTempPath = "/recipes.tmp";
const char* const RecipeManager::kBackupPath = "/recipes.bak";

namespace {
const char* const kHeader = "coffee-recipes v1 ";
}

std::string encodeRecipeCatalog(const std::vector<Recipe>& recipes, const std::string& selected) {
    std::ostringstream body;
    body << "{\"selected\":";
    if (selected.empty()) body << "null";
    else body << '"' << jsonEscape(selected) << '"';
    body << ",\"recipes\":[";
    for (std::size_t i = 0; i < recipes.size(); ++i) {
        if (i) body << ',';
        body << recipeToJson(recipes[i]);
    }
    body << "]}";
    const std::string payload = body.str();
    char crc[16];
    std::snprintf(crc, sizeof(crc), "%08lx\n", static_cast<unsigned long>(crc32(payload)));
    return std::string(kHeader) + crc + payload;
}

RecipeManager::RecipeManager(RecipeStorage& storage, const RecipeLimits& limits)
    : storage_(storage), limits_(limits) {}

bool RecipeManager::decode(const std::string& file, std::vector<Recipe>& recipes, std::string& selected) const {
    const std::string header(kHeader);
    if (file.size() < header.size() + 9 || file.compare(0, header.size(), header) != 0) return false;
    if (file[header.size() + 8] != '\n') return false;
    const std::string crcText = file.substr(header.size(), 8);
    char* end = nullptr;
    const unsigned long expected = std::strtoul(crcText.c_str(), &end, 16);
    if (end != crcText.c_str() + 8) return false;
    const std::string payload = file.substr(header.size() + 9);
    if (crc32(payload) != static_cast<uint32_t>(expected)) return false;

    JsonLimits jsonLimits = recipeJsonLimits();
    jsonLimits.maxDepth = 5;
    JsonValue root;
    if (!parseJson(payload, root, jsonLimits) || !root.isObject() || root.members.size() != 2) return false;
    const JsonValue* sel = root.find("selected");
    const JsonValue* list = root.find("recipes");
    if (!sel || !list || !list->isArray() || list->items.size() > kMaxRecipes) return false;
    if (!sel->isNull() && !sel->isString()) return false;

    std::vector<Recipe> decoded;
    for (std::size_t i = 0; i < list->items.size(); ++i) {
        Recipe recipe;
        ValidationError error;
        if (recipeFromJson(list->items[i], recipe, error) != Result::Ok) return false;
        if (!validRecipeId(recipe.id)) return false;
        for (std::size_t j = 0; j < decoded.size(); ++j)
            if (decoded[j].id == recipe.id) return false;
        decoded.push_back(recipe);
    }
    std::string decodedSelected = sel->isString() ? sel->string : std::string();
    if (!decodedSelected.empty()) {
        bool found = false;
        for (std::size_t j = 0; j < decoded.size(); ++j) found = found || decoded[j].id == decodedSelected;
        if (!found) decodedSelected.clear();
    }
    recipes.swap(decoded);
    selected = decodedSelected;
    return true;
}

Result RecipeManager::begin() {
    recipes_.clear();
    selected_.clear();
    const char* candidates[] = {kPath, kTempPath, kBackupPath};
    bool anyFile = false;
    for (std::size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); ++i) {
        std::string file;
        const Result read = storage_.read(candidates[i], file, kMaxFileBytes);
        if (read == Result::NotFound) continue;
        anyFile = true;
        if (read != Result::Ok) continue;
        if (decode(file, recipes_, selected_)) {
            loadStatus_ = i == 0 ? LoadStatus::Loaded : LoadStatus::Recovered;
            // Restaura o arquivo principal a partir da cópia íntegra.
            if (i != 0) persist(recipes_, selected_);
            return Result::Ok;
        }
    }
    loadStatus_ = anyFile ? LoadStatus::Corrupt : LoadStatus::Empty;
    return anyFile ? Result::Failed : Result::Ok;
}

int RecipeManager::indexOf(const std::string& id) const {
    for (std::size_t i = 0; i < recipes_.size(); ++i)
        if (recipes_[i].id == id) return static_cast<int>(i);
    return -1;
}

bool RecipeManager::inUse(const std::string& id) const { return usage_ && usage_->recipeInUse(id); }

Result RecipeManager::persist(const std::vector<Recipe>& recipes, const std::string& selected) {
    const std::string file = encodeRecipeCatalog(recipes, selected);
    if (file.size() > kMaxFileBytes) return Result::NoSpace;
    if (storage_.write(kTempPath, file) != Result::Ok) {
        storage_.remove(kTempPath);
        return Result::Failed;
    }
    // Confere a cópia temporária antes de substituir o arquivo principal.
    std::string check;
    if (storage_.read(kTempPath, check, kMaxFileBytes) != Result::Ok || check != file) {
        storage_.remove(kTempPath);
        return Result::Failed;
    }
    std::string current;
    if (storage_.read(kPath, current, kMaxFileBytes) == Result::Ok) {
        if (storage_.rename(kPath, kBackupPath) != Result::Ok) return Result::Failed;
    }
    if (storage_.rename(kTempPath, kPath) != Result::Ok) return Result::Failed;
    return Result::Ok;
}

Result RecipeManager::create(const Recipe& recipe, ValidationError* error) {
    Recipe copy = recipe;
    for (std::size_t i = copy.stageCount; i < kMaxStages; ++i) copy.stages[i] = Stage();
    if (validateRecipe(copy, limits_, error) != Result::Ok) return Result::Invalid;
    if (indexOf(copy.id) >= 0) return Result::Conflict;
    if (recipes_.size() >= kMaxRecipes) return Result::NoSpace;
    std::vector<Recipe> next = recipes_;
    next.push_back(copy);
    const Result result = persist(next, selected_);
    if (result == Result::Ok) recipes_.swap(next);
    return result;
}

Result RecipeManager::update(const Recipe& recipe, ValidationError* error) {
    Recipe copy = recipe;
    for (std::size_t i = copy.stageCount; i < kMaxStages; ++i) copy.stages[i] = Stage();
    if (validateRecipe(copy, limits_, error) != Result::Ok) return Result::Invalid;
    const int index = indexOf(copy.id);
    if (index < 0) return Result::NotFound;
    if (inUse(copy.id)) return Result::Conflict;
    std::vector<Recipe> next = recipes_;
    next[static_cast<std::size_t>(index)] = copy;
    const Result result = persist(next, selected_);
    if (result == Result::Ok) recipes_.swap(next);
    return result;
}

Result RecipeManager::save(const Recipe& recipe, ValidationError* error) {
    return indexOf(recipe.id) >= 0 ? update(recipe, error) : create(recipe, error);
}

Result RecipeManager::load(const std::string& id, Recipe& out) const {
    const int index = indexOf(id);
    if (index < 0) return Result::NotFound;
    out = recipes_[static_cast<std::size_t>(index)];
    return Result::Ok;
}

Result RecipeManager::remove(const std::string& id) {
    const int index = indexOf(id);
    if (index < 0) return Result::NotFound;
    if (inUse(id)) return Result::Conflict;
    std::vector<Recipe> next = recipes_;
    next.erase(next.begin() + index);
    const std::string nextSelected = selected_ == id ? std::string() : selected_;
    const Result result = persist(next, nextSelected);
    if (result == Result::Ok) {
        recipes_.swap(next);
        selected_ = nextSelected;
    }
    return result;
}

Result RecipeManager::list(std::string* ids, std::size_t capacity, std::size_t& count) const {
    count = 0;
    if (!ids && capacity) return Result::Invalid;
    for (std::size_t i = 0; i < recipes_.size(); ++i) {
        if (count >= capacity) return Result::NoSpace;
        ids[count++] = recipes_[i].id;
    }
    return Result::Ok;
}

Result RecipeManager::select(const std::string& id) {
    if (indexOf(id) < 0) return Result::NotFound;
    if (selected_ == id) return Result::Ok;
    const Result result = persist(recipes_, id);
    if (result == Result::Ok) selected_ = id;
    return result;
}

Result RecipeManager::selected(std::string& id) const {
    id = selected_;
    return selected_.empty() ? Result::NotFound : Result::Ok;
}

} // namespace coffee

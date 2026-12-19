#include "coffee/services/RecipeCodec.h"

#include <cmath>
#include <cstdio>
#include <sstream>

namespace coffee {
namespace {

Result fail(ValidationError* error, const std::string& field, const char* reason) {
    if (error) {
        error->field = field;
        error->reason = reason;
    }
    return Result::Invalid;
}

std::string stageField(std::size_t index, const char* name) {
    char buffer[40];
    std::snprintf(buffer, sizeof(buffer), "stages[%u].%s", static_cast<unsigned>(index), name);
    return buffer;
}

std::string stagePath(std::size_t index) {
    char buffer[16];
    std::snprintf(buffer, sizeof(buffer), "stages[%u]", static_cast<unsigned>(index));
    return buffer;
}

bool finite(float value) { return std::isfinite(value); }

Result checkRange(float value, float minimum, float maximum, const std::string& field, ValidationError* error) {
    if (!finite(value)) return fail(error, field, "not_finite");
    if (value < minimum || value > maximum) return fail(error, field, "range");
    return Result::Ok;
}

bool hasControl(const std::string& value) {
    for (std::size_t i = 0; i < value.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(value[i]);
        if (c < 0x20 || c == 0x7f) return true;
    }
    return false;
}

bool readNumber(const JsonValue& object, const char* key, const std::string& field, float& out,
                ValidationError& error) {
    const JsonValue* value = object.find(key);
    if (!value) { fail(&error, field, "required"); return false; }
    if (!value->isNumber()) { fail(&error, field, "type"); return false; }
    // O parser já rejeita NaN/infinito; valores fora de float viram infinito aqui.
    out = static_cast<float>(value->number);
    if (!finite(out)) { fail(&error, field, "not_finite"); return false; }
    return true;
}

} // namespace

bool validRecipeId(const std::string& id) {
    if (id.empty() || id.size() > kMaxRecipeIdBytes) return false;
    for (std::size_t i = 0; i < id.size(); ++i) {
        const char c = id[i];
        const bool alnum = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
        if (!alnum && !(i > 0 && (c == '-' || c == '_'))) return false;
    }
    return true;
}

bool limitsCoherent(const RecipeLimits& l) {
    const float values[] = {l.minTemperatureC, l.maxTemperatureC, l.minVolumeMl, l.maxVolumeMl,
                            l.minFlowMlS, l.maxFlowMlS, l.maxWaitS, l.maxTotalVolumeMl};
    for (std::size_t i = 0; i < sizeof(values) / sizeof(values[0]); ++i)
        if (!finite(values[i])) return false;
    return l.minTemperatureC < l.maxTemperatureC && l.minVolumeMl > 0 && l.minVolumeMl <= l.maxVolumeMl &&
           l.minFlowMlS > 0 && l.minFlowMlS <= l.maxFlowMlS && l.maxWaitS >= 0 &&
           l.maxTotalVolumeMl >= l.minVolumeMl;
}

Result validateRecipe(const Recipe& recipe, const RecipeLimits& limits, ValidationError* error) {
    if (!limits.configured) return fail(error, "limits", "not_configured");
    if (!limitsCoherent(limits)) return fail(error, "limits", "invalid_limits");

    if (recipe.id.empty()) return fail(error, "id", "required");
    if (recipe.id.size() > kMaxRecipeIdBytes) return fail(error, "id", "length");
    if (!validRecipeId(recipe.id)) return fail(error, "id", "format");

    if (recipe.name.empty()) return fail(error, "name", "required");
    if (recipe.name.size() > kMaxRecipeNameBytes) return fail(error, "name", "length");
    if (!isValidUtf8(recipe.name) || hasControl(recipe.name)) return fail(error, "name", "format");

    if (checkRange(recipe.temperatureC, limits.minTemperatureC, limits.maxTemperatureC, "temperature_c", error) !=
        Result::Ok)
        return Result::Invalid;

    if (recipe.stageCount < 1 || recipe.stageCount > kMaxStages) return fail(error, "stages", "count");

    double total = 0;
    for (std::size_t i = 0; i < recipe.stageCount; ++i) {
        const Stage& stage = recipe.stages[i];
        if (checkRange(stage.volumeMl, limits.minVolumeMl, limits.maxVolumeMl, stageField(i, "volume_ml"), error) !=
                Result::Ok ||
            checkRange(stage.flowMlS, limits.minFlowMlS, limits.maxFlowMlS, stageField(i, "flow_ml_s"), error) !=
                Result::Ok ||
            checkRange(stage.waitS, 0, limits.maxWaitS, stageField(i, "wait_s"), error) != Result::Ok)
            return Result::Invalid;
        total += stage.volumeMl;
    }
    if (total > limits.maxTotalVolumeMl) return fail(error, "stages", "total_volume");
    return Result::Ok;
}

Result recipeFromJson(const JsonValue& value, Recipe& out, ValidationError& error) {
    out = Recipe();
    if (!value.isObject()) return fail(&error, "", "type");
    for (std::size_t i = 0; i < value.members.size(); ++i) {
        const std::string& key = value.members[i].first;
        if (key != "id" && key != "name" && key != "temperature_c" && key != "stages" && key != "stage_count")
            return fail(&error, "", "unknown_field");
    }

    const JsonValue* id = value.find("id");
    if (!id) return fail(&error, "id", "required");
    if (!id->isString()) return fail(&error, "id", "type");
    out.id = id->string;

    const JsonValue* name = value.find("name");
    if (!name) return fail(&error, "name", "required");
    if (!name->isString()) return fail(&error, "name", "type");
    out.name = name->string;

    if (!readNumber(value, "temperature_c", "temperature_c", out.temperatureC, error)) return Result::Invalid;

    const JsonValue* stages = value.find("stages");
    if (!stages) return fail(&error, "stages", "required");
    if (!stages->isArray()) return fail(&error, "stages", "type");
    if (stages->items.empty() || stages->items.size() > kMaxStages) return fail(&error, "stages", "count");

    const JsonValue* count = value.find("stage_count");
    if (count) {
        if (!count->isNumber()) return fail(&error, "stage_count", "type");
        if (count->number != static_cast<double>(stages->items.size())) return fail(&error, "stage_count", "mismatch");
    }

    out.stageCount = stages->items.size();
    for (std::size_t i = 0; i < out.stageCount; ++i) {
        const JsonValue& stage = stages->items[i];
        if (!stage.isObject()) return fail(&error, stagePath(i), "type");
        for (std::size_t m = 0; m < stage.members.size(); ++m) {
            const std::string& key = stage.members[m].first;
            if (key != "volume_ml" && key != "flow_ml_s" && key != "wait_s")
                return fail(&error, stagePath(i), "unknown_field");
        }
        if (!readNumber(stage, "volume_ml", stageField(i, "volume_ml"), out.stages[i].volumeMl, error) ||
            !readNumber(stage, "flow_ml_s", stageField(i, "flow_ml_s"), out.stages[i].flowMlS, error) ||
            !readNumber(stage, "wait_s", stageField(i, "wait_s"), out.stages[i].waitS, error))
            return Result::Invalid;
    }
    return Result::Ok;
}

std::string recipeToJson(const Recipe& recipe) {
    std::ostringstream out;
    out << "{\"id\":\"" << jsonEscape(recipe.id) << "\",\"name\":\"" << jsonEscape(recipe.name)
        << "\",\"temperature_c\":" << jsonNumber(recipe.temperatureC)
        << ",\"stage_count\":" << recipe.stageCount << ",\"stages\":[";
    for (std::size_t i = 0; i < recipe.stageCount && i < kMaxStages; ++i) {
        if (i) out << ',';
        const Stage& stage = recipe.stages[i];
        out << "{\"volume_ml\":" << jsonNumber(stage.volumeMl) << ",\"flow_ml_s\":" << jsonNumber(stage.flowMlS)
            << ",\"wait_s\":" << jsonNumber(stage.waitS) << '}';
    }
    out << "]}";
    return out.str();
}

std::string limitsToJson(const RecipeLimits& l) {
    std::ostringstream out;
    out << "{\"configured\":" << (l.configured ? "true" : "false") << ",\"max_stages\":" << kMaxStages
        << ",\"max_recipes\":" << kMaxRecipes << ",\"max_id_bytes\":" << kMaxRecipeIdBytes
        << ",\"max_name_bytes\":" << kMaxRecipeNameBytes;
    if (l.configured) {
        out << ",\"temperature_c\":{\"min\":" << jsonNumber(l.minTemperatureC) << ",\"max\":"
            << jsonNumber(l.maxTemperatureC) << "},\"volume_ml\":{\"min\":" << jsonNumber(l.minVolumeMl)
            << ",\"max\":" << jsonNumber(l.maxVolumeMl) << "},\"flow_ml_s\":{\"min\":" << jsonNumber(l.minFlowMlS)
            << ",\"max\":" << jsonNumber(l.maxFlowMlS) << "},\"wait_s\":{\"min\":0,\"max\":"
            << jsonNumber(l.maxWaitS) << "},\"total_volume_ml\":{\"max\":" << jsonNumber(l.maxTotalVolumeMl) << '}';
    }
    out << '}';
    return out.str();
}

JsonLimits recipeJsonLimits() {
    JsonLimits limits;
    limits.maxDepth = 4;
    limits.maxStringBytes = 64;
    limits.maxItems = kMaxRecipes + 2;
    return limits;
}

} // namespace coffee

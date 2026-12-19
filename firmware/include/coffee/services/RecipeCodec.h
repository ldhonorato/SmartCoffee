#pragma once
#include <string>
#include "coffee/models/Types.h"
#include "coffee/util/Json.h"

namespace coffee {

// Erro identificável por campo (RF02 / issue #15). `field` usa o caminho JSON do
// contrato (ex.: "stages[2].flow_ml_s") e nunca contém dados enviados pelo cliente.
struct ValidationError {
    std::string field;
    const char* reason = "";  // required, type, length, format, range, count,
                              // not_finite, unknown_field, mismatch, total_volume,
                              // not_configured, invalid_limits
};

// Validação de domínio. Invalid com erro preenchido; limites não configurados
// ou incoerentes impedem qualquer aceite.
Result validateRecipe(const Recipe& recipe, const RecipeLimits& limits, ValidationError* error = nullptr);
bool validRecipeId(const std::string& id);
bool limitsCoherent(const RecipeLimits& limits);

// Conversão estrutural JSON <-> Recipe no formato do README:
// {"id","name","temperature_c","stages":[{"volume_ml","flow_ml_s","wait_s"}]}
// "stage_count" é opcional e, se presente, deve igualar o tamanho de "stages".
Result recipeFromJson(const JsonValue& value, Recipe& out, ValidationError& error);
std::string recipeToJson(const Recipe& recipe);
std::string limitsToJson(const RecipeLimits& limits);
// Limites de parsing para corpos/arquivos de receita.
JsonLimits recipeJsonLimits();

} // namespace coffee

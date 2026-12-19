#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace coffee {

// CRC-32 (IEEE 802.3, polinômio refletido 0xEDB88320) para detectar corrupção.
uint32_t crc32(const std::string& data);

// Valor JSON mínimo para os contratos da API e do armazenamento.
// Objetos preservam a ordem e não admitem chaves duplicadas.
class JsonValue {
public:
    enum class Type { Null, Bool, Number, String, Array, Object };
    Type type = Type::Null;
    bool boolean = false;
    double number = 0;
    std::string string;
    std::vector<JsonValue> items;
    std::vector<std::pair<std::string, JsonValue>> members;

    bool isNull() const { return type == Type::Null; }
    bool isNumber() const { return type == Type::Number; }
    bool isString() const { return type == Type::String; }
    bool isArray() const { return type == Type::Array; }
    bool isObject() const { return type == Type::Object; }
    // nullptr quando ausente ou se o valor não for objeto.
    const JsonValue* find(const std::string& key) const;
};

struct JsonLimits {
    std::size_t maxDepth = 4;
    std::size_t maxStringBytes = 64;
    std::size_t maxItems = 32;  // por array/objeto
};

// Parser estrito (RFC 8259): UTF-8 válido, sem duplicidades, sem lixo final,
// números finitos. Retorna false sem expor o conteúdo recebido.
bool parseJson(const std::string& input, JsonValue& out, const JsonLimits& limits = JsonLimits());

// Escapa string para JSON; bytes UTF-8 inválidos viram \u00XX.
std::string jsonEscape(const std::string& value);
// Número finito com até 6 casas significativas; NaN/infinito viram null.
std::string jsonNumber(double value);
// Validação de UTF-8 bem formado.
bool isValidUtf8(const std::string& value);

} // namespace coffee

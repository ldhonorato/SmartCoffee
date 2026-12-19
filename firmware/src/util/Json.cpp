#include "coffee/util/Json.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace coffee {

uint32_t crc32(const std::string& data) {
    uint32_t crc = 0xffffffffu;
    for (std::size_t i = 0; i < data.size(); ++i) {
        crc ^= static_cast<unsigned char>(data[i]);
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

const JsonValue* JsonValue::find(const std::string& key) const {
    if (type != Type::Object) return nullptr;
    for (std::size_t i = 0; i < members.size(); ++i)
        if (members[i].first == key) return &members[i].second;
    return nullptr;
}

namespace {

// Retorna o tamanho da sequência UTF-8 válida em value[i] ou 0.
std::size_t utf8SequenceLength(const std::string& value, std::size_t i) {
    const unsigned char c = static_cast<unsigned char>(value[i]);
    if (c < 0x80) return 1;
    std::size_t length = 0;
    if (c >= 0xc2 && c <= 0xdf) length = 2;
    else if (c >= 0xe0 && c <= 0xef) length = 3;
    else if (c >= 0xf0 && c <= 0xf4) length = 4;
    if (length == 0 || value.size() - i < length) return 0;
    for (std::size_t j = 1; j < length; ++j) {
        const unsigned char next = static_cast<unsigned char>(value[i + j]);
        if (next < 0x80 || next > 0xbf) return 0;
        if (j == 1) {
            if (c == 0xe0 && next < 0xa0) return 0;   // overlong
            if (c == 0xed && next >= 0xa0) return 0;  // surrogate
            if (c == 0xf0 && next < 0x90) return 0;   // overlong
            if (c == 0xf4 && next > 0x8f) return 0;   // > U+10FFFF
        }
    }
    return length;
}

void appendUtf8(std::string& out, unsigned long cp) {
    if (cp <= 0x7f) out.push_back(static_cast<char>(cp));
    else if (cp <= 0x7ff) {
        out.push_back(static_cast<char>(0xc0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3f)));
    } else if (cp <= 0xffff) {
        out.push_back(static_cast<char>(0xe0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3f)));
    } else {
        out.push_back(static_cast<char>(0xf0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3f)));
    }
}

class Parser {
public:
    Parser(const std::string& input, const JsonLimits& limits) : in_(input), limits_(limits) {}

    bool parse(JsonValue& out) {
        ws();
        if (!value(out, 0)) return false;
        ws();
        return pos_ == in_.size();
    }

private:
    void ws() {
        while (pos_ < in_.size() && (in_[pos_] == ' ' || in_[pos_] == '\t' || in_[pos_] == '\r' || in_[pos_] == '\n'))
            ++pos_;
    }
    bool consume(char c) {
        if (pos_ >= in_.size() || in_[pos_] != c) return false;
        ++pos_;
        return true;
    }
    bool literal(const char* text) {
        std::size_t i = 0;
        while (text[i]) {
            if (pos_ + i >= in_.size() || in_[pos_ + i] != text[i]) return false;
            ++i;
        }
        pos_ += i;
        return true;
    }

    bool value(JsonValue& out, std::size_t depth) {
        if (pos_ >= in_.size()) return false;
        const char c = in_[pos_];
        if (c == '{') return object(out, depth + 1);
        if (c == '[') return array(out, depth + 1);
        if (c == '"') { out.type = JsonValue::Type::String; return string(out.string); }
        if (c == 't') { out.type = JsonValue::Type::Bool; out.boolean = true; return literal("true"); }
        if (c == 'f') { out.type = JsonValue::Type::Bool; out.boolean = false; return literal("false"); }
        if (c == 'n') { out.type = JsonValue::Type::Null; return literal("null"); }
        return number(out);
    }

    bool object(JsonValue& out, std::size_t depth) {
        if (depth > limits_.maxDepth) return false;
        out.type = JsonValue::Type::Object;
        consume('{');
        ws();
        if (consume('}')) return true;
        for (;;) {
            if (out.members.size() >= limits_.maxItems) return false;
            std::string key;
            if (pos_ >= in_.size() || in_[pos_] != '"' || !string(key)) return false;
            if (out.find(key)) return false;  // chave duplicada
            ws();
            if (!consume(':')) return false;
            ws();
            out.members.push_back(std::make_pair(key, JsonValue()));
            if (!value(out.members.back().second, depth)) return false;
            ws();
            if (consume('}')) return true;
            if (!consume(',')) return false;
            ws();
        }
    }

    bool array(JsonValue& out, std::size_t depth) {
        if (depth > limits_.maxDepth) return false;
        out.type = JsonValue::Type::Array;
        consume('[');
        ws();
        if (consume(']')) return true;
        for (;;) {
            if (out.items.size() >= limits_.maxItems) return false;
            out.items.push_back(JsonValue());
            if (!value(out.items.back(), depth)) return false;
            ws();
            if (consume(']')) return true;
            if (!consume(',')) return false;
            ws();
        }
    }

    bool hex4(unsigned long& value) {
        if (in_.size() - pos_ < 4) return false;
        value = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = in_[pos_++];
            value <<= 4;
            if (c >= '0' && c <= '9') value |= static_cast<unsigned long>(c - '0');
            else if (c >= 'a' && c <= 'f') value |= static_cast<unsigned long>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') value |= static_cast<unsigned long>(c - 'A' + 10);
            else return false;
        }
        return true;
    }

    bool string(std::string& out) {
        if (!consume('"')) return false;
        out.clear();
        while (pos_ < in_.size()) {
            const unsigned char c = static_cast<unsigned char>(in_[pos_]);
            if (c == '"') { ++pos_; return true; }
            if (c < 0x20) return false;
            if (c != '\\') {
                const std::size_t length = utf8SequenceLength(in_, pos_);
                if (length == 0) return false;
                out.append(in_, pos_, length);
                pos_ += length;
            } else {
                ++pos_;
                if (pos_ >= in_.size()) return false;
                const char escaped = in_[pos_++];
                switch (escaped) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    case 'u': {
                        unsigned long cp = 0;
                        if (!hex4(cp)) return false;
                        if (cp >= 0xd800 && cp <= 0xdbff) {
                            unsigned long low = 0;
                            if (!consume('\\') || !consume('u') || !hex4(low) || low < 0xdc00 || low > 0xdfff)
                                return false;
                            cp = 0x10000 + ((cp - 0xd800) << 10) + (low - 0xdc00);
                        } else if (cp >= 0xdc00 && cp <= 0xdfff) {
                            return false;
                        }
                        appendUtf8(out, cp);
                        break;
                    }
                    default: return false;
                }
            }
            if (out.size() > limits_.maxStringBytes) return false;
        }
        return false;
    }

    bool number(JsonValue& out) {
        const std::size_t start = pos_;
        consume('-');
        if (pos_ >= in_.size()) return false;
        if (in_[pos_] == '0') {
            ++pos_;
        } else if (in_[pos_] >= '1' && in_[pos_] <= '9') {
            while (pos_ < in_.size() && in_[pos_] >= '0' && in_[pos_] <= '9') ++pos_;
        } else {
            return false;
        }
        if (consume('.')) {
            const std::size_t digits = pos_;
            while (pos_ < in_.size() && in_[pos_] >= '0' && in_[pos_] <= '9') ++pos_;
            if (pos_ == digits) return false;
        }
        if (pos_ < in_.size() && (in_[pos_] == 'e' || in_[pos_] == 'E')) {
            ++pos_;
            if (pos_ < in_.size() && (in_[pos_] == '+' || in_[pos_] == '-')) ++pos_;
            const std::size_t digits = pos_;
            while (pos_ < in_.size() && in_[pos_] >= '0' && in_[pos_] <= '9') ++pos_;
            if (pos_ == digits) return false;
        }
        if (pos_ - start > 32) return false;
        const std::string text = in_.substr(start, pos_ - start);
        char* end = nullptr;
        const double parsed = std::strtod(text.c_str(), &end);
        if (end != text.c_str() + text.size() || !std::isfinite(parsed)) return false;
        out.type = JsonValue::Type::Number;
        out.number = parsed;
        return true;
    }

    const std::string& in_;
    const JsonLimits& limits_;
    std::size_t pos_ = 0;
};

} // namespace

bool parseJson(const std::string& input, JsonValue& out, const JsonLimits& limits) {
    out = JsonValue();
    Parser parser(input, limits);
    if (parser.parse(out)) return true;
    out = JsonValue();
    return false;
}

bool isValidUtf8(const std::string& value) {
    for (std::size_t i = 0; i < value.size();) {
        const std::size_t length = utf8SequenceLength(value, i);
        if (length == 0) return false;
        i += length;
    }
    return true;
}

std::string jsonEscape(const std::string& value) {
    static const char hex[] = "0123456789abcdef";
    std::string out;
    out.reserve(value.size() + 8);
    for (std::size_t i = 0; i < value.size();) {
        const unsigned char c = static_cast<unsigned char>(value[i]);
        switch (c) {
            case '"': out += "\\\""; ++i; continue;
            case '\\': out += "\\\\"; ++i; continue;
            case '\b': out += "\\b"; ++i; continue;
            case '\f': out += "\\f"; ++i; continue;
            case '\n': out += "\\n"; ++i; continue;
            case '\r': out += "\\r"; ++i; continue;
            case '\t': out += "\\t"; ++i; continue;
            default: break;
        }
        if (c < 0x20) {
            out += "\\u00";
            out.push_back(hex[c >> 4]);
            out.push_back(hex[c & 0x0f]);
            ++i;
            continue;
        }
        const std::size_t length = utf8SequenceLength(value, i);
        if (length == 0) {
            out += "\\u00";
            out.push_back(hex[c >> 4]);
            out.push_back(hex[c & 0x0f]);
            ++i;
        } else {
            out.append(value, i, length);
            i += length;
        }
    }
    return out;
}

std::string jsonNumber(double value) {
    if (!std::isfinite(value)) return "null";
    if (value == 0) return "0";  // evita "-0"
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.6g", value);
    return buffer;
}

} // namespace coffee

#include "coffee/network/WebServer.h"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <vector>
#include "coffee/core/BrewController.h"
#include "coffee/services/RecipeManager.h"
#include "coffee/util/Json.h"

#if defined(ARDUINO_ARCH_ESP32)
#include <Arduino.h>
#include <LittleFS.h>
#include <WiFi.h>
#endif

namespace coffee {
namespace {

const char* staStateName(StaState state) {
    switch (state) {
        case StaState::Idle: return "idle";
        case StaState::Waiting: return "waiting";
        case StaState::Connecting: return "connecting";
        case StaState::Connected: return "connected";
    }
    return "unknown";
}

const char* wifiErrorName(WifiError error) {
    switch (error) {
        case WifiError::None: return "none";
        case WifiError::NotFound: return "not_found";
        case WifiError::AuthFailed: return "auth_failed";
        case WifiError::Timeout: return "timeout";
        case WifiError::Lost: return "lost";
        case WifiError::Driver: return "driver";
    }
    return "unknown";
}

HttpResponse jsonResponse(unsigned status, const std::string& body) {
    HttpResponse response;
    response.status = status;
    response.contentType = "application/json; charset=utf-8";
    response.body = body;
    return response;
}

HttpResponse errorResponse(unsigned status, const char* code) {
    return jsonResponse(status, std::string("{\"error\":{\"code\":\"") + code + "\"}}");
}

bool startsWith(const std::string& value, const char* prefix) {
    const std::string p(prefix);
    return value.compare(0, p.size(), p) == 0;
}

std::string lowerAscii(std::string value) {
    for (std::size_t i = 0; i < value.size(); ++i)
        value[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(value[i])));
    return value;
}

bool isJsonContentType(const std::string& contentType) {
    std::string value = lowerAscii(contentType);
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value[0]))) value.erase(0, 1);
    const std::size_t semicolon = value.find(';');
    if (semicolon != std::string::npos) value.resize(semicolon);
    while (!value.empty() && std::isspace(static_cast<unsigned char>(value[value.size() - 1]))) value.erase(value.size() - 1);
    return value == "application/json";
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

// Parser estrito e limitado ao contrato {"ssid":"...","password":"..."}.
// Não aceita campos desconhecidos, chaves duplicadas, valores não-string ou lixo final.
class NetworkConfigJsonParser {
public:
    explicit NetworkConfigJsonParser(const std::string& input) : input_(input), pos_(0) {}

    bool parse(NetworkConfig& config) {
        skipWhitespace();
        if (!consume('{')) return false;
        bool hasSsid = false;
        bool hasPassword = false;
        skipWhitespace();
        if (consume('}')) return false;
        while (pos_ < input_.size()) {
            std::string key;
            std::string value;
            if (!parseString(key)) return false;
            skipWhitespace();
            if (!consume(':')) return false;
            skipWhitespace();
            if (!parseString(value)) return false;
            if (key == "ssid") {
                if (hasSsid) return false;
                hasSsid = true;
                config.ssid = value;
            } else if (key == "password") {
                if (hasPassword) return false;
                hasPassword = true;
                config.password = value;
            } else {
                return false;
            }
            skipWhitespace();
            if (consume('}')) break;
            if (!consume(',')) return false;
            skipWhitespace();
        }
        skipWhitespace();
        return hasSsid && hasPassword && pos_ == input_.size();
    }

private:
    void skipWhitespace() {
        while (pos_ < input_.size() && (input_[pos_] == ' ' || input_[pos_] == '\t' ||
               input_[pos_] == '\r' || input_[pos_] == '\n')) ++pos_;
    }

    bool consume(char expected) {
        if (pos_ >= input_.size() || input_[pos_] != expected) return false;
        ++pos_;
        return true;
    }

    bool readContinuation(unsigned char& value) {
        if (pos_ >= input_.size()) return false;
        value = static_cast<unsigned char>(input_[pos_++]);
        return value >= 0x80 && value <= 0xbf;
    }

    bool readHex4(unsigned long& value) {
        if (input_.size() - pos_ < 4) return false;
        value = 0;
        for (unsigned i = 0; i < 4; ++i) {
            const char c = input_[pos_++];
            value <<= 4;
            if (c >= '0' && c <= '9') value |= static_cast<unsigned long>(c - '0');
            else if (c >= 'a' && c <= 'f') value |= static_cast<unsigned long>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') value |= static_cast<unsigned long>(c - 'A' + 10);
            else return false;
        }
        return true;
    }

    bool parseString(std::string& out) {
        if (!consume('"')) return false;
        out.clear();
        while (pos_ < input_.size()) {
            const unsigned char c = static_cast<unsigned char>(input_[pos_++]);
            if (c == '"') return true;
            if (c < 0x20) return false;
            if (c != '\\') {
                if (c < 0x80) {
                    out.push_back(static_cast<char>(c));
                } else {
                    // JSON em HTTP deve ser UTF-8 válido: rejeita bytes soltos,
                    // overlongs, surrogates codificados e code points > U+10FFFF.
                    unsigned char continuation1 = 0;
                    if (c >= 0xc2 && c <= 0xdf) {
                        if (!readContinuation(continuation1)) return false;
                        out.push_back(static_cast<char>(c));
                        out.push_back(static_cast<char>(continuation1));
                    } else if (c >= 0xe0 && c <= 0xef) {
                        unsigned char continuation2 = 0;
                        if (!readContinuation(continuation1) || !readContinuation(continuation2)) return false;
                        if ((c == 0xe0 && continuation1 < 0xa0) ||
                            (c == 0xed && continuation1 >= 0xa0)) return false;
                        out.push_back(static_cast<char>(c));
                        out.push_back(static_cast<char>(continuation1));
                        out.push_back(static_cast<char>(continuation2));
                    } else if (c >= 0xf0 && c <= 0xf4) {
                        unsigned char continuation2 = 0;
                        unsigned char continuation3 = 0;
                        if (!readContinuation(continuation1) || !readContinuation(continuation2) ||
                            !readContinuation(continuation3)) return false;
                        if ((c == 0xf0 && continuation1 < 0x90) ||
                            (c == 0xf4 && continuation1 > 0x8f)) return false;
                        out.push_back(static_cast<char>(c));
                        out.push_back(static_cast<char>(continuation1));
                        out.push_back(static_cast<char>(continuation2));
                        out.push_back(static_cast<char>(continuation3));
                    } else {
                        return false;
                    }
                }
                if (out.size() > 64) return false;
                continue;
            }
            if (pos_ >= input_.size()) return false;
            const char escaped = input_[pos_++];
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
                    if (!readHex4(cp)) return false;
                    if (cp >= 0xd800 && cp <= 0xdbff) {
                        if (input_.size() - pos_ < 6 || input_[pos_] != '\\' || input_[pos_ + 1] != 'u') return false;
                        pos_ += 2;
                        unsigned long low = 0;
                        if (!readHex4(low) || low < 0xdc00 || low > 0xdfff) return false;
                        cp = 0x10000 + ((cp - 0xd800) << 10) + (low - 0xdc00);
                    } else if (cp >= 0xdc00 && cp <= 0xdfff) {
                        return false;
                    }
                    if (cp < 0x20 || cp == 0x7f) return false;
                    appendUtf8(out, cp);
                    break;
                }
                default: return false;
            }
            if (out.size() > 64) return false;
        }
        return false;
    }

    const std::string& input_;
    std::size_t pos_;
};

} // namespace

WebServer::WebServer(WifiManager& wifi, const std::string& bearerToken)
    : wifi_(wifi), bearerToken_(bearerToken)
#if defined(ARDUINO_ARCH_ESP32)
    , http_(80)
#endif
{}

bool WebServer::tokenConfigured() const {
    if (bearerToken_.size() < kMinTokenBytes || bearerToken_.size() > kMaxTokenBytes) return false;
    for (std::size_t i = 0; i < bearerToken_.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(bearerToken_[i]);
        if (c < 0x21 || c > 0x7e) return false;
    }
    return true;
}

bool WebServer::authorized(const HttpRequest& request) const {
    if (!tokenConfigured()) return false;
    const std::string prefix = "Bearer ";
    if (request.authorization.size() != prefix.size() + bearerToken_.size()) return false;
    if (request.authorization.compare(0, prefix.size(), prefix) != 0) return false;

    // Comparação sem saída antecipada por caractere. O tamanho é validado antes.
    unsigned int difference = 0;
    for (std::size_t i = 0; i < bearerToken_.size(); ++i)
        difference |= static_cast<unsigned int>(static_cast<unsigned char>(request.authorization[prefix.size() + i]) ^
                                                static_cast<unsigned char>(bearerToken_[i]));
    return difference == 0;
}

namespace {

// Rotas conhecidas e métodos permitidos. Mantida em um só lugar para que o
// preflight (sem efeitos) e o despacho concordem.
enum class Route { None, NetworkStatus, NetworkScan, NetworkConfig, Limits, Recipes, RecipeItem, Selection,
                   BrewStart, BrewCancel, BrewAcknowledge, BrewHeater, Status };

const char* const kRecipePrefix = "/api/v1/recipes/";

Route resolveRoute(const std::string& path) {
    if (path == "/api/v1/network/status") return Route::NetworkStatus;
    if (path == "/api/v1/network/scan") return Route::NetworkScan;
    if (path == "/api/v1/network/config") return Route::NetworkConfig;
    if (path == "/api/v1/limits") return Route::Limits;
    if (path == "/api/v1/recipes") return Route::Recipes;
    if (startsWith(path, kRecipePrefix) && path.size() > std::string(kRecipePrefix).size()) return Route::RecipeItem;
    if (path == "/api/v1/selection") return Route::Selection;
    if (path == "/api/v1/brew/start") return Route::BrewStart;
    if (path == "/api/v1/brew/cancel") return Route::BrewCancel;
    if (path == "/api/v1/brew/acknowledge") return Route::BrewAcknowledge;
    if (path == "/api/v1/brew/heater") return Route::BrewHeater;
    if (path == "/api/v1/status") return Route::Status;
    return Route::None;
}

bool methodAllowed(Route route, HttpMethod method) {
    switch (route) {
        case Route::NetworkStatus:
        case Route::NetworkScan:
        case Route::Limits:
        case Route::Status: return method == HttpMethod::Get;
        case Route::NetworkConfig: return method == HttpMethod::Put;
        case Route::Recipes: return method == HttpMethod::Get || method == HttpMethod::Post;
        case Route::RecipeItem:
            return method == HttpMethod::Get || method == HttpMethod::Put || method == HttpMethod::Delete;
        case Route::Selection: return method == HttpMethod::Get || method == HttpMethod::Put;
        case Route::BrewStart:
        case Route::BrewCancel:
        case Route::BrewAcknowledge:
        case Route::BrewHeater: return method == HttpMethod::Post;
        case Route::None: return false;
    }
    return false;
}

bool hasBody(HttpMethod method) {
    return method == HttpMethod::Post || method == HttpMethod::Put || method == HttpMethod::Patch ||
           method == HttpMethod::Delete;
}

std::string validationBody(const char* code, const ValidationError& error) {
    // field/reason vêm do esquema do servidor, nunca do conteúdo enviado.
    return std::string("{\"error\":{\"code\":\"") + code + "\",\"field\":\"" + jsonEscape(error.field) +
           "\",\"reason\":\"" + jsonEscape(error.reason ? error.reason : "") + "\"}}";
}

// Corpo de comando: vazio ou objeto JSON. recipeId preenchido se houver "recipe_id".
bool parseCommandBody(const std::string& body, bool allowRecipeId, std::string& recipeId, bool& hasRecipeId) {
    recipeId.clear();
    hasRecipeId = false;
    if (body.empty()) return true;
    JsonValue value;
    if (!parseJson(body, value) || !value.isObject()) return false;
    for (std::size_t i = 0; i < value.members.size(); ++i) {
        if (!allowRecipeId || value.members[i].first != "recipe_id" || !value.members[i].second.isString())
            return false;
        recipeId = value.members[i].second.string;
        hasRecipeId = true;
    }
    return true;
}

std::string optionalNumber(bool valid, double value) { return valid ? jsonNumber(value) : "null"; }

} // namespace

void WebServer::attach(RecipeManager* recipes, BrewController* brew, const LoopMonitor* loop) {
    recipes_ = recipes;
    brew_ = brew;
    loop_ = loop;
}

std::size_t WebServer::maxBodyBytes(const std::string& path) {
    switch (resolveRoute(path)) {
        case Route::NetworkConfig: return kMaxConfigBodyBytes;
        case Route::Recipes:
        case Route::RecipeItem: return kMaxRecipeBodyBytes;
        case Route::Selection:
        case Route::BrewStart:
        case Route::BrewCancel:
        case Route::BrewAcknowledge:
        case Route::BrewHeater: return kMaxCommandBodyBytes;
        default: return 0;
    }
}

HttpResponse WebServer::preflight(const HttpRequest& request) const {
    HttpResponse ok;
    ok.status = 0;
    if (!startsWith(request.path, "/api/")) return errorResponse(404, "not_found");
    if (!tokenConfigured()) return errorResponse(503, "authorization_not_configured");

    // API limitada à interface AP e ao Host com IP literal do AP. Vale para todas
    // as rotas, inclusive receitas e comandos de preparo.
    if (!request.localApHost || request.host.empty())
        return errorResponse(403, "origin_forbidden");

    // Leituras podem omitir Origin (compatibilidade com clientes same-origin).
    // Toda mutação exige Origin explícito e exatamente same-origin.
    const bool mutatingMethod = hasBody(request.method);
    if ((!request.origin.empty() && request.origin != "http://" + request.host) ||
        (mutatingMethod && request.origin.empty()))
        return errorResponse(403, "origin_forbidden");
    if (!authorized(request)) return errorResponse(401, "unauthorized");

    const Route route = resolveRoute(request.path);
    if (route == Route::None) return errorResponse(404, "not_found");
    if (!methodAllowed(route, request.method)) return errorResponse(405, "method_not_allowed");

    if (hasBody(request.method)) {
        // Corpo obrigatório: configuração de rede, criação/edição e seleção.
        const bool bodyRequired = route == Route::NetworkConfig || route == Route::Selection ||
                                  route == Route::BrewHeater ||
                                  (route == Route::Recipes && request.method == HttpMethod::Post) ||
                                  (route == Route::RecipeItem && request.method == HttpMethod::Put);
        if (!request.contentLengthPresent && !bodyRequired) return ok;  // sem corpo (ex.: DELETE)
        if (!request.contentLengthValid) return errorResponse(400, "invalid_content_length");
        const std::size_t limit = maxBodyBytes(request.path);
        if (request.contentLength > limit) return errorResponse(413, "payload_too_large");
        if ((request.contentLength > 0 || route == Route::NetworkConfig) && !isJsonContentType(request.contentType))
            return errorResponse(415, "unsupported_media_type");
    }
    return ok;
}

HttpResponse WebServer::handle(const HttpRequest& request) {
    const HttpResponse guard = preflight(request);
    if (guard.status != 0) return guard;
    if (hasBody(request.method)) {
        if (request.body.size() > maxBodyBytes(request.path)) return errorResponse(413, "payload_too_large");
        if (request.contentLength != request.body.size()) return errorResponse(400, "invalid_content_length");
    }
    return route(request);
}

HttpResponse WebServer::route(const HttpRequest& request) {
    switch (resolveRoute(request.path)) {
        case Route::NetworkStatus: return networkStatus();
        case Route::NetworkScan: return networkScan(request);
        case Route::NetworkConfig: return networkConfig(request);
        case Route::Limits: return limits();
        case Route::Recipes: return request.method == HttpMethod::Get ? recipesList() : recipesCreate(request);
        case Route::RecipeItem: {
            const std::string id = request.path.substr(std::string(kRecipePrefix).size());
            // Ids fora do formato nunca existem; não ecoa o valor recebido.
            if (!validRecipeId(id)) return errorResponse(404, "recipe_not_found");
            if (request.method == HttpMethod::Get) return recipeGet(id);
            if (request.method == HttpMethod::Put) return recipeUpdate(id, request);
            return recipeDelete(id);
        }
        case Route::Selection: return request.method == HttpMethod::Get ? selectionGet() : selectionPut(request);
        case Route::BrewStart: return brewStart(request);
        case Route::BrewCancel: return brewCancel(request);
        case Route::BrewAcknowledge: return brewAcknowledge(request);
        case Route::BrewHeater: return brewHeater(request);
        case Route::Status: return brewStatus();
        case Route::None: break;
    }
    return errorResponse(404, "not_found");
}

HttpResponse WebServer::limits() const {
    if (!recipes_) return errorResponse(503, "recipes_unavailable");
    return jsonResponse(200, limitsToJson(recipes_->limits()));
}

HttpResponse WebServer::recipesList() const {
    if (!recipes_) return errorResponse(503, "recipes_unavailable");
    std::ostringstream body;
    std::string selected;
    recipes_->selected(selected);
    body << "{\"selected\":";
    if (selected.empty()) body << "null";
    else body << '"' << jsonEscape(selected) << '"';
    const RecipeManager::LoadStatus status = recipes_->loadStatus();
    body << ",\"storage\":\""
         << (status == RecipeManager::LoadStatus::Corrupt ? "corrupt" :
             status == RecipeManager::LoadStatus::Recovered ? "recovered" :
             status == RecipeManager::LoadStatus::NotLoaded ? "not_loaded" : "ok")
         << "\",\"max_recipes\":" << kMaxRecipes << ",\"recipes\":[";
    for (std::size_t i = 0; i < recipes_->size(); ++i) {
        if (i) body << ',';
        body << recipeToJson(recipes_->at(i));
    }
    body << "]}";
    return jsonResponse(200, body.str());
}

namespace {
HttpResponse recipeWriteError(Result result, const ValidationError& error) {
    switch (result) {
        case Result::Invalid:
            if (error.field == "limits") return errorResponse(503, "limits_not_configured");
            return jsonResponse(422, validationBody("invalid_recipe", error));
        case Result::Conflict: return errorResponse(409, "recipe_conflict");
        case Result::NotFound: return errorResponse(404, "recipe_not_found");
        case Result::NoSpace: return errorResponse(409, "catalog_full");
        default: return errorResponse(503, "storage_failed");
    }
}

bool parseRecipeBody(const std::string& body, Recipe& recipe, ValidationError& error, HttpResponse& failure) {
    JsonValue value;
    if (body.empty() || !parseJson(body, value, recipeJsonLimits())) {
        failure = errorResponse(400, "invalid_json");
        return false;
    }
    if (recipeFromJson(value, recipe, error) != Result::Ok) {
        failure = jsonResponse(422, validationBody("invalid_recipe", error));
        return false;
    }
    return true;
}
} // namespace

HttpResponse WebServer::recipesCreate(const HttpRequest& request) {
    if (!recipes_) return errorResponse(503, "recipes_unavailable");
    Recipe recipe;
    ValidationError error;
    HttpResponse failure;
    if (!parseRecipeBody(request.body, recipe, error, failure)) return failure;
    const Result result = recipes_->create(recipe, &error);
    if (result != Result::Ok) return recipeWriteError(result, error);
    Recipe stored;
    recipes_->load(recipe.id, stored);
    return jsonResponse(201, recipeToJson(stored));
}

HttpResponse WebServer::recipeGet(const std::string& id) const {
    if (!recipes_) return errorResponse(503, "recipes_unavailable");
    Recipe recipe;
    if (recipes_->load(id, recipe) != Result::Ok) return errorResponse(404, "recipe_not_found");
    return jsonResponse(200, recipeToJson(recipe));
}

HttpResponse WebServer::recipeUpdate(const std::string& id, const HttpRequest& request) {
    if (!recipes_) return errorResponse(503, "recipes_unavailable");
    Recipe recipe;
    ValidationError error;
    HttpResponse failure;
    if (!parseRecipeBody(request.body, recipe, error, failure)) return failure;
    if (recipe.id != id) {
        error.field = "id";
        error.reason = "mismatch";
        return jsonResponse(422, validationBody("invalid_recipe", error));
    }
    const Result result = recipes_->update(recipe, &error);
    if (result != Result::Ok) return recipeWriteError(result, error);
    return jsonResponse(200, recipeToJson(recipe));
}

HttpResponse WebServer::recipeDelete(const std::string& id) {
    if (!recipes_) return errorResponse(503, "recipes_unavailable");
    const Result result = recipes_->remove(id);
    if (result == Result::Ok) return jsonResponse(200, "{\"status\":\"deleted\"}");
    if (result == Result::Conflict) return errorResponse(409, "recipe_in_use");
    ValidationError none;
    return recipeWriteError(result, none);
}

HttpResponse WebServer::selectionGet() const {
    if (!recipes_) return errorResponse(503, "recipes_unavailable");
    std::string selected;
    if (recipes_->selected(selected) != Result::Ok) return jsonResponse(200, "{\"recipe_id\":null}");
    return jsonResponse(200, "{\"recipe_id\":\"" + jsonEscape(selected) + "\"}");
}

HttpResponse WebServer::selectionPut(const HttpRequest& request) {
    if (!recipes_) return errorResponse(503, "recipes_unavailable");
    std::string id;
    bool hasId = false;
    if (!parseCommandBody(request.body, true, id, hasId) || !hasId) return errorResponse(400, "invalid_json");
    if (!validRecipeId(id)) return errorResponse(404, "recipe_not_found");
    const Result result = recipes_->select(id);
    if (result == Result::NotFound) return errorResponse(404, "recipe_not_found");
    if (result != Result::Ok) return errorResponse(503, "storage_failed");
    return jsonResponse(200, "{\"recipe_id\":\"" + jsonEscape(id) + "\"}");
}

HttpResponse WebServer::brewStart(const HttpRequest& request) {
    if (!recipes_ || !brew_) return errorResponse(503, "brew_unavailable");
    std::string id;
    bool hasId = false;
    if (!parseCommandBody(request.body, true, id, hasId)) return errorResponse(400, "invalid_json");
    if (!hasId && recipes_->selected(id) != Result::Ok) return errorResponse(409, "no_recipe_selected");
    if (!validRecipeId(id)) return errorResponse(404, "recipe_not_found");
    Recipe recipe;
    if (recipes_->load(id, recipe) != Result::Ok) return errorResponse(404, "recipe_not_found");
    ValidationError error;
    const Result result = brew_->start(recipe, recipes_->limits(), &error);
    switch (result) {
        case Result::Ok: return jsonResponse(202, brewStatus().body);
        case Result::Busy: return errorResponse(409, "brew_busy");
        case Result::Invalid: return jsonResponse(422, validationBody("invalid_recipe", error));
        case Result::Unsafe:
            return error.field == "limits" ? errorResponse(503, "limits_not_configured")
                                           : errorResponse(409, "fault_active");
        default: return errorResponse(503, "brew_unavailable");
    }
}

HttpResponse WebServer::brewCancel(const HttpRequest& request) {
    if (!brew_) return errorResponse(503, "brew_unavailable");
    std::string id;
    bool hasId = false;
    if (!parseCommandBody(request.body, false, id, hasId)) return errorResponse(400, "invalid_json");
    brew_->cancel();  // idempotente
    return jsonResponse(200, brewStatus().body);
}

HttpResponse WebServer::brewAcknowledge(const HttpRequest& request) {
    if (!brew_) return errorResponse(503, "brew_unavailable");
    std::string id;
    bool hasId = false;
    if (!parseCommandBody(request.body, false, id, hasId)) return errorResponse(400, "invalid_json");
    const Result result = brew_->acknowledge();
    if (result == Result::Unsafe) return errorResponse(409, "fault_active");
    if (result == Result::Conflict) return errorResponse(409, "nothing_to_acknowledge");
    return jsonResponse(200, brewStatus().body);
}

HttpResponse WebServer::brewHeater(const HttpRequest& request) {
    if (!brew_) return errorResponse(503, "brew_unavailable");
    JsonValue value;
    if (!parseJson(request.body, value) || !value.isObject() || value.members.size() != 1)
        return errorResponse(400, "invalid_json");
    const JsonValue* permitted = value.find("permitted");
    if (!permitted || permitted->type != JsonValue::Type::Bool) return errorResponse(400, "invalid_json");
    if (brew_->setHeaterPermitted(permitted->boolean) != Result::Ok)
        return errorResponse(409, "brew_active");
    return jsonResponse(200, brewStatus().body);
}

HttpResponse WebServer::brewStatus() const {
    if (!brew_) return errorResponse(503, "brew_unavailable");
    const Status& st = brew_->status();
    const SensorSnapshot& s = st.sensors;
    const bool running = brew_->active();
    std::ostringstream body;
    body << "{\"state\":\"" << brewStateName(st.state) << "\",\"fault\":\"" << faultName(st.fault)
         << "\",\"active\":" << (running ? "true" : "false") << ",\"recipe_id\":";
    if (st.recipeId.empty()) body << "null";
    else body << '"' << jsonEscape(st.recipeId) << '"';
    const bool hasRecipe = st.state != BrewState::Idle;
    body << ",\"stage_index\":" << (hasRecipe ? std::to_string(st.stageIndex) : std::string("null"))
         << ",\"stage_count\":" << st.stageCount
         << ",\"progress\":" << jsonNumber(st.progress)
         << ",\"temperature_c\":" << optionalNumber(s.temperatureValid, s.temperatureC)
         << ",\"target_temperature_c\":" << optionalNumber(hasRecipe, st.targetTemperatureC)
         << ",\"flow_ml_s\":" << optionalNumber(s.flowValid, s.flowMlS)
         << ",\"stage_volume_ml\":" << jsonNumber(st.stageVolumeMl)
         << ",\"dispensed_ml\":" << jsonNumber(st.dispensedMl)
         << ",\"total_volume_ml\":" << jsonNumber(st.totalVolumeMl)
         << ",\"wait_remaining_s\":" << jsonNumber(st.waitRemainingS)
         << ",\"heater_duty\":" << jsonNumber(st.heaterDuty)
         << ",\"pump_duty\":" << jsonNumber(st.pumpDuty)
         << ",\"heater_permitted\":" << (st.heaterPermitted ? "true" : "false")
         << ",\"sensors\":{\"valid\":" << (s.valid ? "true" : "false")
         << ",\"temperature_valid\":" << (s.temperatureValid ? "true" : "false")
         << ",\"flow_valid\":" << (s.flowValid ? "true" : "false")
         << ",\"flow_estimated\":" << (s.flowEstimated ? "true" : "false")
         << ",\"water_valid\":" << (s.waterValid ? "true" : "false")
         << ",\"water_present\":" << (s.waterValid ? (s.waterPresent ? "true" : "false") : "null")
         << ",\"sampled_at_ms\":" << s.sampledAtMs << '}';
    if (loop_) body << ",\"loop\":{\"max_gap_us\":" << loop_->maxGapUs() << ",\"mean_gap_us\":" << loop_->meanGapUs() << '}';
    body << '}';
    return jsonResponse(200, body.str());
}

HttpResponse WebServer::networkStatus() const {
    std::ostringstream body;
    body << "{\"mode\":\"ap+sta\",\"ap_active\":" << (wifi_.apActive() ? "true" : "false")
         << ",\"sta_state\":\"" << staStateName(wifi_.state())
         << "\",\"connected\":" << (wifi_.state() == StaState::Connected ? "true" : "false")
         << ",\"last_error\":\"" << wifiErrorName(wifi_.lastError()) << "\"}";
    return jsonResponse(200, body.str());
}

HttpResponse WebServer::networkScan(const HttpRequest& request) {
    if (request.refreshScan || wifi_.scanStatus() == ScanStatus::Idle) {
        const Result result = wifi_.scan();
        if (result == Result::Busy) return errorResponse(409, "scan_busy");
        if (result != Result::Ok) return errorResponse(503, "scan_unavailable");
    }

    if (wifi_.scanStatus() == ScanStatus::Running)
        return jsonResponse(202, "{\"status\":\"running\"}");
    if (wifi_.scanStatus() == ScanStatus::Failed)
        return errorResponse(503, "scan_failed");
    if (wifi_.scanStatus() != ScanStatus::Done)
        return errorResponse(503, "scan_unavailable");

    const std::vector<ScanNetwork>& networks = wifi_.scanResults();
    std::ostringstream body;
    body << "{\"status\":\"done\",\"networks\":[";
    for (std::size_t i = 0; i < networks.size(); ++i) {
        if (i) body << ',';
        body << "{\"ssid\":\"" << jsonEscape(networks[i].ssid) << "\",\"rssi\":"
             << networks[i].rssi << ",\"secured\":" << (networks[i].secured ? "true" : "false") << '}';
    }
    body << "]}";
    return jsonResponse(200, body.str());
}

HttpResponse WebServer::networkConfig(const HttpRequest& request) {
    if (!request.contentLengthValid) return errorResponse(400, "invalid_content_length");
    if (request.contentLength > kMaxConfigBodyBytes || request.body.size() > kMaxConfigBodyBytes)
        return errorResponse(413, "payload_too_large");
    if (request.contentLength != request.body.size())
        return errorResponse(400, "invalid_content_length");
    if (!isJsonContentType(request.contentType))
        return errorResponse(415, "unsupported_media_type");

    NetworkConfig config;
    NetworkConfigJsonParser parser(request.body);
    if (request.body.empty() || !parser.parse(config)) return errorResponse(400, "invalid_json");

    const Result result = wifi_.connect(config);
    if (result == Result::Invalid) return errorResponse(422, "invalid_network_config");
    if (result == Result::Busy) return errorResponse(409, "network_busy");
    if (result != Result::Ok) return errorResponse(503, "network_unavailable");

    // Nunca ecoa SSID/senha. O resultado confirma apenas que a tentativa foi agendada.
    return jsonResponse(202, "{\"status\":\"accepted\",\"sta_state\":\"waiting\"}");
}

#if defined(ARDUINO_ARCH_ESP32)
namespace {
// Um único handler para toda a API e para qualquer método com corpo: o core
// chama raw() em blocos e nunca materializa/loga o corpo (que pode conter a
// senha Wi-Fi). Métodos com corpo fora de /api/ são recusados no RAW_START.
class ApiRequestHandler : public RequestHandler {
public:
    explicit ApiRequestHandler(WebServer& owner) : owner_(owner) {}
    bool canHandle(HTTPMethod method, String uri) override {
        return uri.startsWith("/api/") || method != HTTP_GET;
    }
    bool canRaw(String uri) override {
        (void)uri;
        return true;
    }
    bool handle(::WebServer& server, HTTPMethod method, String uri) override {
        (void)server;
        (void)method;
        (void)uri;
        owner_.handlePlatformRequest();
        return true;
    }
    void raw(::WebServer& server, String uri, HTTPRaw& raw) override {
        (void)server;
        (void)uri;
        (void)raw;
        owner_.handlePlatformRawBody();
    }

private:
    WebServer& owner_;
};
} // namespace
#endif

Result WebServer::begin() {
    if (!tokenConfigured()) return Result::Invalid;
#if defined(ARDUINO_ARCH_ESP32)
    if (!LittleFS.begin(false)) return Result::Failed;
    if (!LittleFS.exists("/index.html")) return Result::Failed;

    const char* headers[] = {"Authorization", "Origin", "Host", "Content-Length", "Content-Type"};
    http_.collectHeaders(headers, sizeof(headers) / sizeof(headers[0]));
    static ApiRequestHandler apiHandler(*this);  // uma instância de WebServer por firmware
    http_.addHandler(&apiHandler);
    http_.onNotFound([this]() { handlePlatformRequest(); });
    http_.begin();
    httpStarted_ = true;
    return Result::Ok;
#else
    return Result::NotImplemented;
#endif
}

void WebServer::tick(uint32_t /*nowMs*/) {
#if defined(ARDUINO_ARCH_ESP32)
    if (httpStarted_) http_.handleClient();
#endif
}

#if defined(ARDUINO_ARCH_ESP32)
HttpRequest WebServer::platformRequest() {
    String uri = http_.uri();
    const int queryStart = uri.indexOf('?');
    if (queryStart >= 0) uri = uri.substring(0, queryStart);

    HttpRequest request;
    request.method = http_.method() == HTTP_GET ? HttpMethod::Get :
                     http_.method() == HTTP_POST ? HttpMethod::Post :
                     http_.method() == HTTP_PUT ? HttpMethod::Put :
                     http_.method() == HTTP_PATCH ? HttpMethod::Patch :
                     http_.method() == HTTP_DELETE ? HttpMethod::Delete : HttpMethod::Other;
    request.path = uri.c_str();
    request.authorization = http_.header("Authorization").c_str();
    request.origin = http_.header("Origin").c_str();
    request.host = http_.header("Host").c_str();
    request.contentType = http_.header("Content-Type").c_str();
    const String rawLength = http_.header("Content-Length");
    request.contentLengthPresent = rawLength.length() != 0;
    request.contentLengthValid = request.contentLengthPresent;
    if (request.contentLengthValid) {
        std::size_t parsedLength = 0;
        for (unsigned i = 0; i < rawLength.length(); ++i) {
            const char digit = rawLength[i];
            if (digit < '0' || digit > '9' ||
                parsedLength > (static_cast<std::size_t>(-1) - static_cast<std::size_t>(digit - '0')) / 10) {
                request.contentLengthValid = false;
                break;
            }
            parsedLength = parsedLength * 10 + static_cast<std::size_t>(digit - '0');
        }
        request.contentLength = request.contentLengthValid ? parsedLength : 0;
    }
    request.refreshScan = http_.hasArg("refresh") && http_.arg("refresh") == "1";

    String hostOnly = String(request.host.c_str());
    const int colon = hostOnly.lastIndexOf(':');
    if (colon >= 0) {
        if (hostOnly.substring(colon + 1) != "80") hostOnly = "";
        else hostOnly = hostOnly.substring(0, colon);
    }
    WiFiClient client = http_.client();
    const IPAddress apIp = WiFi.softAPIP();
    request.localApHost = client.localIP() == apIp && hostOnly == apIp.toString();
    if (!request.localApHost && allowStation_ && WiFi.status() == WL_CONNECTED) {
        const IPAddress staIp = WiFi.localIP();
        request.localApHost = client.localIP() == staIp && hostOnly == staIp.toString();
    }
    if (request.localApHost) request.host = hostOnly.c_str(); // normaliza :80
    return request;
}

void WebServer::sendApiResponse(const HttpResponse& response) {
    http_.sendHeader("Cache-Control", "no-store");
    http_.sendHeader("X-Content-Type-Options", "nosniff");
    http_.sendHeader("Referrer-Policy", "no-referrer");
    http_.sendHeader("X-Frame-Options", "DENY");
    http_.sendHeader("Content-Security-Policy", "default-src 'self'; object-src 'none'; base-uri 'none'; frame-ancestors 'none'");
    http_.send(response.status, response.contentType.c_str(), response.body.c_str());
}

void WebServer::handlePlatformRawBody() {
    HTTPRaw& raw = http_.raw();
    if (raw.status == RAW_START) {
        rawConfigBody_.clear();
        rawConfigBodyComplete_ = false;
        rawConfigBodyRejected_ = false;

        // Guardas, rota/método e cabeçalhos ANTES de ler o payload. preflight()
        // não tem efeitos colaterais: comandos só executam em handlePlatformRequest.
        const HttpRequest request = platformRequest();
        const HttpResponse guard = startsWith(request.path, "/api/") ?
                                   preflight(request) : errorResponse(405, "method_not_allowed");
        if (guard.status != 0) {
            sendApiResponse(guard);
            rawConfigBodyRejected_ = true;
            http_.client().stop();
        }
        return;
    }

    if (rawConfigBodyRejected_) return;

    if (raw.status == RAW_WRITE) {
        // O core lê blocos fixos (HTTP_RAW_BUFLEN); acumula só até o limite da rota.
        const std::size_t limit = maxBodyBytes(std::string(http_.uri().c_str()));
        if (raw.totalSize > limit || raw.currentSize > limit - rawConfigBody_.size()) {
            sendApiResponse(errorResponse(413, "payload_too_large"));
            rawConfigBody_.clear();
            rawConfigBodyComplete_ = false;
            rawConfigBodyRejected_ = true;
            http_.client().stop();
            return;
        }
        rawConfigBody_.append(reinterpret_cast<const char*>(raw.buf), raw.currentSize);
        return;
    }

    if (raw.status == RAW_END) {
        rawConfigBodyComplete_ = true;
    } else if (raw.status == RAW_ABORTED) {
        rawConfigBody_.clear();
        rawConfigBodyComplete_ = false;
    }
}

void WebServer::handlePlatformRequest() {
    // RAW_START pode já ter enviado um erro e encerrado o socket. Se o core
    // ainda concluir o parser, não envie uma segunda resposta no mesmo request.
    if (http_.method() != HTTP_GET && rawConfigBodyRejected_) {
        rawConfigBody_.clear();
        rawConfigBodyComplete_ = false;
        rawConfigBodyRejected_ = false;
        return;
    }
    if (http_.method() == HTTP_GET) {
        // Limpa estado residual quando uma leitura chega após RAW_ABORTED.
        rawConfigBody_.clear();
        rawConfigBodyComplete_ = false;
        rawConfigBodyRejected_ = false;
    }
    const String uri = http_.uri();
    if (startsWith(std::string(uri.c_str()), "/api/")) {
        HttpRequest request = platformRequest();
        if (http_.method() != HTTP_GET) {
            // Corpo incompleto (abortado) nunca é despachado como válido.
            request.body = rawConfigBodyComplete_ ? rawConfigBody_ : std::string();
            if (!rawConfigBodyComplete_ && request.contentLengthPresent) request.contentLengthValid = false;
            for (std::size_t i = 0; i < rawConfigBody_.size(); ++i) rawConfigBody_[i] = 0;
            rawConfigBody_.clear();
            rawConfigBodyComplete_ = false;
            rawConfigBodyRejected_ = false;
        }
        sendApiResponse(handle(request));
        for (std::size_t i = 0; i < request.body.size(); ++i) request.body[i] = 0;
        return;
    }
    if (http_.method() != HTTP_GET) {
        sendApiResponse(errorResponse(405, "method_not_allowed"));
        return;
    }
    sendStaticAsset(uri.c_str());
}

void WebServer::sendStaticAsset(const std::string& path) {
    // Assets públicos para permitir o login, mas somente pela rede de gestão AP.
    if (!platformRequest().localApHost) {
        sendApiResponse(errorResponse(403, "origin_forbidden"));
        return;
    }
    const char* filePath = nullptr;
    const char* contentType = "text/plain; charset=utf-8";
    if (path == "/" || path == "/index.html") {
        filePath = "/index.html";
        contentType = "text/html; charset=utf-8";
    } else if (path == "/app.js") {
        filePath = "/app.js";
        contentType = "application/javascript; charset=utf-8";
    } else if (path == "/recipes.js") {
        filePath = "/recipes.js";
        contentType = "application/javascript; charset=utf-8";
    } else if (path == "/brew.js") {
        filePath = "/brew.js";
        contentType = "application/javascript; charset=utf-8";
    } else if (path == "/style.css") {
        filePath = "/style.css";
        contentType = "text/css; charset=utf-8";
    } else {
        http_.send(404, "application/json; charset=utf-8", "{\"error\":{\"code\":\"not_found\"}}");
        return;
    }

    File file = LittleFS.open(filePath, "r");
    if (!file) {
        http_.send(404, "application/json; charset=utf-8", "{\"error\":{\"code\":\"asset_not_found\"}}");
        return;
    }
    http_.sendHeader("Cache-Control", "no-store");
    http_.sendHeader("X-Content-Type-Options", "nosniff");
    http_.sendHeader("Referrer-Policy", "no-referrer");
    http_.sendHeader("X-Frame-Options", "DENY");
    http_.sendHeader("Content-Security-Policy", "default-src 'self'; object-src 'none'; base-uri 'none'; frame-ancestors 'none'");
    http_.streamFile(file, contentType);
    file.close();
}
#endif

} // namespace coffee

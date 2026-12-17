#include "coffee/network/WebServer.h"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <vector>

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

std::string jsonEscape(const std::string& value) {
    std::ostringstream out;
    static const char hex[] = "0123456789abcdef";
    for (std::size_t i = 0; i < value.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(value[i]);
        switch (c) {
            case '"': out << "\\\""; continue;
            case '\\': out << "\\\\"; continue;
            case '\b': out << "\\b"; continue;
            case '\f': out << "\\f"; continue;
            case '\n': out << "\\n"; continue;
            case '\r': out << "\\r"; continue;
            case '\t': out << "\\t"; continue;
            default: break;
        }
        if (c < 0x20) {
            out << "\\u00" << hex[c >> 4] << hex[c & 0x0f];
            continue;
        }
        if (c < 0x80) {
            out << static_cast<char>(c);
            continue;
        }

        // Preserve valid UTF-8 but escape malformed octets so the JSON response
        // remains valid even when an access point broadcasts a non-UTF-8 SSID.
        std::size_t sequenceLength = 0;
        if (c >= 0xc2 && c <= 0xdf) sequenceLength = 2;
        else if (c >= 0xe0 && c <= 0xef) sequenceLength = 3;
        else if (c >= 0xf0 && c <= 0xf4) sequenceLength = 4;

        bool valid = sequenceLength != 0 && value.size() - i >= sequenceLength;
        for (std::size_t j = 1; valid && j < sequenceLength; ++j) {
            const unsigned char continuation = static_cast<unsigned char>(value[i + j]);
            valid = continuation >= 0x80 && continuation <= 0xbf;
            if (j == 1 && sequenceLength == 3 && c == 0xe0 && continuation < 0xa0) valid = false;
            if (j == 1 && sequenceLength == 3 && c == 0xed && continuation >= 0xa0) valid = false;
            if (j == 1 && sequenceLength == 4 && c == 0xf0 && continuation < 0x90) valid = false;
            if (j == 1 && sequenceLength == 4 && c == 0xf4 && continuation > 0x8f) valid = false;
        }
        if (valid) {
            out.write(value.data() + i, static_cast<std::streamsize>(sequenceLength));
            i += sequenceLength - 1;
        } else {
            out << "\\u00" << hex[c >> 4] << hex[c & 0x0f];
        }
    }
    return out.str();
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

HttpResponse WebServer::handle(const HttpRequest& request) {
    if (!startsWith(request.path, "/api/")) return errorResponse(404, "not_found");
    if (!tokenConfigured()) return errorResponse(503, "authorization_not_configured");

    // API limitada à interface AP e ao Host com IP literal do AP. Isso é
    // obrigatório também para futuras rotas de receitas e comandos.
    if (!request.localApHost || request.host.empty())
        return errorResponse(403, "origin_forbidden");

    // Leituras podem omitir Origin (compatibilidade com clientes same-origin).
    // Toda mutação atual ou futura exige Origin explícito e exatamente same-origin.
    const bool mutatingMethod = request.method == HttpMethod::Post ||
                                request.method == HttpMethod::Put ||
                                request.method == HttpMethod::Patch ||
                                request.method == HttpMethod::Delete;
    if ((!request.origin.empty() && request.origin != "http://" + request.host) ||
        (mutatingMethod && request.origin.empty()))
        return errorResponse(403, "origin_forbidden");
    if (!authorized(request)) return errorResponse(401, "unauthorized");

    if (request.path == "/api/v1/network/status") {
        if (request.method != HttpMethod::Get) return errorResponse(405, "method_not_allowed");
        return networkStatus();
    }
    if (request.path == "/api/v1/network/scan") {
        if (request.method != HttpMethod::Get) return errorResponse(405, "method_not_allowed");
        return networkScan(request);
    }
    if (request.path == "/api/v1/network/config") {
        if (request.method != HttpMethod::Put) return errorResponse(405, "method_not_allowed");
        return networkConfig(request);
    }
    return errorResponse(404, "not_found");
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

Result WebServer::begin() {
    if (!tokenConfigured()) return Result::Invalid;
#if defined(ARDUINO_ARCH_ESP32)
    if (!LittleFS.begin(false)) return Result::Failed;
    if (!LittleFS.exists("/index.html")) return Result::Failed;

    const char* headers[] = {"Authorization", "Origin", "Host", "Content-Length", "Content-Type"};
    http_.collectHeaders(headers, sizeof(headers) / sizeof(headers[0]));
    // Arduino WebServer lê/loga corpos PUT genéricos antes do handler. O callback
    // raw evita materializar/registrar o JSON de configuração (que contém senha).
    const auto configHandler = [this]() { handlePlatformRequest(); };
    const auto rawBodyHandler = [this]() { handlePlatformRawBody(); };
    http_.on("/api/v1/network/config", HTTP_PUT, configHandler, rawBodyHandler);
    // Todos os métodos com corpo nos endpoints conhecidos usam callback raw:
    // métodos não permitidos são recusados no RAW_START, antes de consumir body.
    const HTTPMethod writeMethods[] = {HTTP_POST, HTTP_PUT, HTTP_PATCH, HTTP_DELETE};
    const char* getOnlyRoutes[] = {"/api/v1/network/status", "/api/v1/network/scan",
                                   "/", "/index.html", "/app.js", "/style.css"};
    for (std::size_t route = 0; route < sizeof(getOnlyRoutes) / sizeof(getOnlyRoutes[0]); ++route) {
        for (std::size_t method = 0; method < sizeof(writeMethods) / sizeof(writeMethods[0]); ++method) {
            http_.on(getOnlyRoutes[route], writeMethods[method], configHandler, rawBodyHandler);
        }
    }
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
    request.contentLengthValid = rawLength.length() != 0;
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

        // Pré-valida origem e Bearer antes de ler o payload. Chamar handle()
        // com corpo vazio não inicia conexão: retorna 400 após as guardas,
        // 401/403/405/413/503 para as recusas anteriores ao parser JSON.
        const HttpRequest request = platformRequest();
        const HttpResponse preflight = startsWith(request.path, "/api/") ?
                                       handle(request) : errorResponse(405, "method_not_allowed");
        if (preflight.status == 401 || preflight.status == 403 ||
            preflight.status == 405 || preflight.status == 413 ||
            preflight.status == 415 || preflight.status == 503) {
            sendApiResponse(preflight);
            rawConfigBody_.clear();
            rawConfigBodyComplete_ = false;
            rawConfigBodyRejected_ = true;
            http_.client().stop();
            return;
        }
        if (!request.contentLengthValid || http_.clientContentLength() <= 0) {
            // O contrato requer Content-Length decimal explícito para JSON PUT.
            sendApiResponse(errorResponse(400, "invalid_content_length"));
            rawConfigBody_.clear();
            rawConfigBodyComplete_ = false;
            rawConfigBodyRejected_ = true;
            http_.client().stop();
            return;
        }
        return;
    }

    if (rawConfigBodyRejected_) return;

    if (raw.status == RAW_WRITE) {
        // A leitura do core ocorre em blocos fixos (1436 bytes), mas somente
        // acumulamos até 256 bytes. Um Content-Length maior já foi recusado
        // no RAW_START, antes de consumir o corpo.
        if (raw.totalSize > kMaxConfigBodyBytes ||
            raw.currentSize > kMaxConfigBodyBytes - rawConfigBody_.size()) {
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
        if (request.method == HttpMethod::Put && request.path == "/api/v1/network/config") {
            request.body = rawConfigBodyComplete_ ? rawConfigBody_ : std::string();
            rawConfigBody_.clear();
            rawConfigBodyComplete_ = false;
            rawConfigBodyRejected_ = false;
        }
        sendApiResponse(handle(request));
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

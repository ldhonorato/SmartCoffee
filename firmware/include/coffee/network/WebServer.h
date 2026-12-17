#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include "coffee/network/WifiManager.h"

#if defined(ARDUINO_ARCH_ESP32)
#include <WebServer.h>
#endif

namespace coffee {

enum class HttpMethod { Get, Post, Put, Patch, Delete, Other };

// Estrutura independente do transporte para testar contratos HTTP no host.
struct HttpRequest {
    HttpMethod method = HttpMethod::Other;
    std::string path;
    std::string body;
    std::string contentType;
    std::string authorization;
    std::string origin;
    std::string host;
    std::size_t contentLength = 0;
    bool contentLengthValid = true;
    bool localApHost = false;
    bool refreshScan = false;
};

struct HttpResponse {
    unsigned status = 500;
    std::string contentType = "application/json; charset=utf-8";
    std::string body;
};

class WebServer {
public:
    static const std::size_t kMaxConfigBodyBytes = 256;
    static const std::size_t kMinTokenBytes = 32;
    static const std::size_t kMaxTokenBytes = 128;

    WebServer(WifiManager& wifi, const std::string& bearerToken);

    // O token é obrigatório; no ESP32 também monta LittleFS e inicia HTTP na porta 80.
    Result begin();
    void tick(uint32_t nowMs);

    // Núcleo de roteamento puro para testes de host; nunca inclui credenciais na resposta.
    HttpResponse handle(const HttpRequest& request);

private:
    bool tokenConfigured() const;
    bool authorized(const HttpRequest& request) const;
    HttpResponse networkScan(const HttpRequest& request);
    HttpResponse networkConfig(const HttpRequest& request);
    HttpResponse networkStatus() const;
    void handlePlatformRequest();
    void handlePlatformRawBody();
    HttpRequest platformRequest();
    void sendApiResponse(const HttpResponse& response);
    void sendStaticAsset(const std::string& path);

    WifiManager& wifi_;
    const std::string bearerToken_;
#if defined(ARDUINO_ARCH_ESP32)
    ::WebServer http_;
    bool httpStarted_ = false;
    std::string rawConfigBody_;
    bool rawConfigBodyComplete_ = false;
    bool rawConfigBodyRejected_ = false;
#endif
};

} // namespace coffee

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include "coffee/network/WifiManager.h"
#include "coffee/util/LoopMonitor.h"

#if defined(ARDUINO_ARCH_ESP32)
#include <WebServer.h>
#endif

namespace coffee {

class RecipeManager;
class BrewController;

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
    bool contentLengthValid = true;   // cabeçalho presente e decimal
    bool contentLengthPresent = true; // ausência só é aceita em rotas sem corpo obrigatório
    // Interface permitida + Host igual ao IP literal dessa interface.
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
    static const std::size_t kMaxRecipeBodyBytes = 1024;
    static const std::size_t kMaxCommandBodyBytes = 128;
    static const std::size_t kMinTokenBytes = 32;
    static const std::size_t kMaxTokenBytes = 128;

    WebServer(WifiManager& wifi, const std::string& bearerToken);

    // O token é obrigatório; no ESP32 também monta LittleFS e inicia HTTP na porta 80.
    Result begin();
    void tick(uint32_t nowMs);

    // Serviços de receitas (RF02) e preparo (RF03/RF04). Sem eles, as rotas
    // correspondentes respondem 503. Os ponteiros devem viver mais que o servidor.
    void attach(RecipeManager* recipes, BrewController* brew, const LoopMonitor* loop = nullptr);
    // SOMENTE BANCADA: aceita também a interface STA (IP literal da rede local).
    // Bearer e Origin continuam obrigatórios. Padrão: desligado (só AP).
    void allowStationAccess(bool allow) { allowStation_ = allow; }

    // Núcleo de roteamento puro para testes de host; nunca inclui credenciais na resposta.
    HttpResponse handle(const HttpRequest& request);
    // Guardas (origem, Host, Bearer), rota/método e cabeçalhos de corpo, SEM efeitos
    // colaterais. status == 0 significa que o corpo pode ser lido.
    HttpResponse preflight(const HttpRequest& request) const;
    // Tamanho máximo do corpo aceito na rota (0 = sem corpo).
    static std::size_t maxBodyBytes(const std::string& path);

private:
    bool tokenConfigured() const;
    bool authorized(const HttpRequest& request) const;
    HttpResponse route(const HttpRequest& request);
    HttpResponse limits() const;
    HttpResponse recipesList() const;
    HttpResponse recipesCreate(const HttpRequest& request);
    HttpResponse recipeGet(const std::string& id) const;
    HttpResponse recipeUpdate(const std::string& id, const HttpRequest& request);
    HttpResponse recipeDelete(const std::string& id);
    HttpResponse selectionGet() const;
    HttpResponse selectionPut(const HttpRequest& request);
    HttpResponse brewStart(const HttpRequest& request);
    HttpResponse brewCancel(const HttpRequest& request);
    HttpResponse brewAcknowledge(const HttpRequest& request);
    HttpResponse brewHeater(const HttpRequest& request);
    HttpResponse brewStatus() const;
    HttpResponse networkScan(const HttpRequest& request);
    HttpResponse networkConfig(const HttpRequest& request);
    HttpResponse networkStatus() const;
public:
    // Adaptadores do core Arduino (usados pelo RequestHandler interno).
    void handlePlatformRequest();
    void handlePlatformRawBody();

private:
    HttpRequest platformRequest();
    void sendApiResponse(const HttpResponse& response);
    void sendStaticAsset(const std::string& path);

    WifiManager& wifi_;
    const std::string bearerToken_;
    RecipeManager* recipes_ = nullptr;
    BrewController* brew_ = nullptr;
    const LoopMonitor* loop_ = nullptr;
    bool allowStation_ = false;
#if defined(ARDUINO_ARCH_ESP32)
    ::WebServer http_;
    bool httpStarted_ = false;
    std::string rawConfigBody_;
    bool rawConfigBodyComplete_ = false;
    bool rawConfigBodyRejected_ = false;
#endif
};

} // namespace coffee

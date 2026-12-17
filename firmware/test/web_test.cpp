#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
#include "coffee/network/WebServer.h"

using namespace coffee;

struct FakeDriver : WifiDriver {
    LinkStatus linkState = LinkStatus::Pending;
    ScanStatus scanState = ScanStatus::Running;
    std::vector<ScanNetwork> networks;
    NetworkConfig lastConfig;
    bool apStarted = true;
    int scansStarted = 0;
    int staStarted = 0;

    bool startAp(const std::string&, const std::string&) override { return apStarted; }
    bool startSta(const NetworkConfig& config) override { ++staStarted; lastConfig = config; return true; }
    void stopSta() override { linkState = LinkStatus::Pending; }
    LinkStatus link() override { return linkState; }
    bool startScan() override { ++scansStarted; scanState = ScanStatus::Running; return true; }
    ScanStatus pollScan(std::vector<ScanNetwork>& out) override {
        if (scanState == ScanStatus::Done) out = networks;
        return scanState;
    }
    void stopScan() override { scanState = ScanStatus::Failed; }
};

static const std::string kToken = "a-unique-test-token-with-at-least-32-chars";

HttpRequest authorizedRequest(HttpMethod method, const std::string& path) {
    HttpRequest request;
    request.method = method;
    request.path = path;
    request.authorization = "Bearer " + kToken;
    request.origin = "http://192.168.4.1";
    request.host = "192.168.4.1";
    request.localApHost = true;
    return request;
}

int main() {
    FakeDriver driver;
    WifiManager wifi(driver, "CoffeeMaker", "ap-password-unique");
    assert(wifi.begin() == Result::Ok);
    WebServer web(wifi, kToken);

    // Leitura de status exige Bearer válido e origem same-origin através da interface AP.
    {
        HttpRequest request = authorizedRequest(HttpMethod::Get, "/api/v1/network/status");
        HttpResponse response = web.handle(request);
        assert(response.status == 200);
        assert(response.body.find("ap+sta") != std::string::npos);
        assert(response.body.find("password") == std::string::npos);
        assert(response.body.find("ap-password-unique") == std::string::npos);
        assert(response.body.find(kToken) == std::string::npos);
    }
    {
        HttpRequest request = authorizedRequest(HttpMethod::Get, "/api/v1/network/status");
        request.origin.clear(); // GET same-origin pode omitir Origin no navegador
        assert(web.handle(request).status == 200);
        request.origin = "http://192.168.4.1";
        request.authorization.clear();
        assert(web.handle(request).status == 401);
        request.authorization = "Bearer token-errado";
        assert(web.handle(request).status == 401);
    }
    {
        HttpRequest request = authorizedRequest(HttpMethod::Get, "/api/v1/network/scan");
        request.authorization.clear();
        assert(web.handle(request).status == 401);
    }
    {
        HttpRequest request = authorizedRequest(HttpMethod::Get, "/api/v1/network/status");
        request.origin = "http://site-externo.example";
        HttpResponse response = web.handle(request);
        assert(response.status == 403);
        assert(response.body.find(kToken) == std::string::npos);
        request.origin = "http://192.168.4.1";
        request.localApHost = false; // conexão chegou pela STA, não pela rede de gestão AP
        assert(web.handle(request).status == 403);
    }
    {
        // Token enviado como query string nunca autentica uma requisição.
        HttpRequest request = authorizedRequest(HttpMethod::Get,
            std::string("/api/v1/brew/start?token=") + kToken);
        request.authorization.clear();
        assert(web.handle(request).status == 401);
    }
    {
        // Todos os verbos de mutação (incluindo comandos futuros) exigem Origin explícito.
        const HttpMethod mutationMethods[] = {
            HttpMethod::Post, HttpMethod::Put, HttpMethod::Patch, HttpMethod::Delete
        };
        for (std::size_t i = 0; i < sizeof(mutationMethods) / sizeof(mutationMethods[0]); ++i) {
            HttpRequest request = authorizedRequest(mutationMethods[i], "/api/v1/brew/start");
            request.origin.clear();
            HttpResponse response = web.handle(request);
            assert(response.status == 403);
            assert(response.body.find(kToken) == std::string::npos);

            request.origin = "http://site-externo.example";
            assert(web.handle(request).status == 403);

            request.origin = "http://192.168.4.1";
            request.authorization.clear();
            assert(web.handle(request).status == 401);

            request.authorization = "Bearer " + kToken;
            // A rota de comando ainda não foi implementada; o guard global autoriza
            // a origem/token, mas o roteador retorna 404 sem executar qualquer mutação.
            assert(web.handle(request).status == 404);
        }
    }
    {
        HttpRequest request = authorizedRequest(HttpMethod::Get, "/api/v1/network/status");
        request.method = HttpMethod::Put;
        assert(web.handle(request).status == 405);
        request.path = "/api/v1/network/no-such-route";
        assert(web.handle(request).status == 404);
    }

    // Scan é assíncrono: 202 enquanto executa, 200 e resultados após o tick.
    {
        HttpRequest request = authorizedRequest(HttpMethod::Get, "/api/v1/network/scan");
        HttpResponse response = web.handle(request);
        assert(response.status == 202 && driver.scansStarted == 1);
        wifi.tick(100);
        driver.networks = {{"rede-\"principal", -41, true}, {"rede-aberta", -77, false},
                           {std::string("ssid-") + static_cast<char>(0xc0), -82, true}};
        driver.scanState = ScanStatus::Done;
        wifi.tick(101);
        response = web.handle(request);
        assert(response.status == 200);
        assert(response.body.find("rede-\\\"principal") != std::string::npos);
        assert(response.body.find("-41") != std::string::npos);
        assert(response.body.find("\"secured\":true") != std::string::npos);
        assert(response.body.find("ssid-\\u00c0") != std::string::npos);
        assert(response.body.find(kToken) == std::string::npos);
        assert(response.body.find("ap-password-unique") == std::string::npos);
    }
    {
        HttpRequest request = authorizedRequest(HttpMethod::Get, "/api/v1/network/scan");
        request.refreshScan = true;
        assert(web.handle(request).status == 202);
        assert(driver.scansStarted == 2);
    }

    // O scan disparado acima termina antes de exercitar a configuração STA.
    driver.scanState = ScanStatus::Done;
    wifi.tick(150);

    // PUT válido agenda a tentativa, mas nunca devolve ou registra as credenciais.
    {
        HttpRequest request = authorizedRequest(HttpMethod::Put, "/api/v1/network/config");
        request.contentType = "application/json; charset=utf-8";
        request.body = "{\"ssid\":\"casa\",\"password\":\"senha-super-secreta\"}";
        request.contentLength = request.body.size();
        HttpResponse response = web.handle(request);
        assert(response.status == 202);
        assert(response.body.find("senha-super-secreta") == std::string::npos);
        wifi.tick(200);
        assert(driver.staStarted == 1);
        assert(driver.lastConfig.ssid == "casa");
        assert(driver.lastConfig.password == "senha-super-secreta");
    }

    // JSON malformado, campos desconhecidos/duplicados e tipos incorretos são rejeitados.
    {
        const char* invalidBodies[] = {
            "{", "{\"ssid\":\"casa\"}",
            "{\"ssid\":\"casa\",\"password\":\"abcdefgh\",}",
            "{\"ssid\":\"casa\",\"ssid\":\"outra\",\"password\":\"abcdefgh\"}",
            "{\"ssid\":\"casa\",\"password\":8}",
            "{\"ssid\":\"casa\",\"password\":\"abcdefgh\",\"extra\":true}",
            "{\"ssid\":\"casa\\uD800\",\"password\":\"abcdefgh\"}"
        };
        for (std::size_t i = 0; i < sizeof(invalidBodies) / sizeof(invalidBodies[0]); ++i) {
            HttpRequest request = authorizedRequest(HttpMethod::Put, "/api/v1/network/config");
            request.contentType = "application/json";
            request.body = invalidBodies[i];
            request.contentLength = request.body.size();
            HttpResponse response = web.handle(request);
            assert(response.status == 400);
            assert(response.body.find("abcdefgh") == std::string::npos);
        }
    }
    {
        HttpRequest request = authorizedRequest(HttpMethod::Put, "/api/v1/network/config");
        request.contentType = "application/json";
        request.body = std::string("{\"ssid\":\"") + static_cast<char>(0xc0) +
                       static_cast<char>(0xaf) + "\",\"password\":\"abcdefgh\"}";
        request.contentLength = request.body.size();
        assert(web.handle(request).status == 400); // sequência UTF-8 overlong
    }
    {
        HttpRequest request = authorizedRequest(HttpMethod::Put, "/api/v1/network/config");
        request.contentType = "application/json";
        request.body = "{}";
        request.contentLength = request.body.size();
        request.contentLengthValid = false;
        assert(web.handle(request).status == 400);
    }
    {
        HttpRequest request = authorizedRequest(HttpMethod::Put, "/api/v1/network/config");
        request.contentType = "application/json";
        request.body.assign(WebServer::kMaxConfigBodyBytes + 1, 'x');
        request.contentLength = request.body.size();
        assert(web.handle(request).status == 413);
    }
    {
        HttpRequest request = authorizedRequest(HttpMethod::Put, "/api/v1/network/config");
        request.contentType = "text/plain";
        request.body = "{}";
        request.contentLength = request.body.size();
        assert(web.handle(request).status == 415);
        request.contentType = "application/json";
        request.body = "{\"ssid\":\"casa\",\"password\":\"curta\"}";
        request.contentLength = request.body.size();
        assert(web.handle(request).status == 422);
    }
    {
        HttpRequest request = authorizedRequest(HttpMethod::Put, "/api/v1/network/config");
        request.authorization.clear();
        request.contentType = "application/json";
        request.body = "{\"ssid\":\"casa\",\"password\":\"senha-super-secreta\"}";
        request.contentLength = request.body.size();
        assert(web.handle(request).status == 401);
        request.authorization = "Bearer " + kToken;
        request.origin.clear();
        assert(web.handle(request).status == 403); // mutações exigem Origin explícito
    }
    {
        WebServer noToken(wifi, "too-short");
        HttpRequest request = authorizedRequest(HttpMethod::Get, "/api/v1/network/status");
        assert(noToken.begin() == Result::Invalid);
        assert(noToken.handle(request).status == 503);
    }

    std::puts("WebServer: OK");
}

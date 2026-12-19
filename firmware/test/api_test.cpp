// API de receitas (#17) e de preparo/monitoramento (#32) sobre serviços reais
// com armazenamento e planta simulados.
#include <cstdio>
#include <cstdlib>
#include <string>
#include "coffee/core/BrewController.h"
#include "coffee/network/WebServer.h"
#include "coffee/services/RecipeManager.h"
#include "coffee/util/Json.h"
#include "sim/Doubles.h"
#include "sim/Fixtures.h"
#include "sim/PlantSimulator.h"

#define CHECK(cond)                                                               \
    do {                                                                          \
        if (!(cond)) {                                                            \
            std::fprintf(stderr, "%s:%d: CHECK falhou: %s\n", __FILE__, __LINE__, #cond); \
            std::exit(1);                                                         \
        }                                                                         \
    } while (0)

using namespace coffee;
using namespace coffee::sim;

namespace {

struct NullDriver : WifiDriver {
    bool startAp(const std::string&, const std::string&) override { return true; }
    bool startSta(const NetworkConfig&) override { return true; }
    void stopSta() override {}
    LinkStatus link() override { return LinkStatus::Pending; }
    bool startScan() override { return true; }
    ScanStatus pollScan(std::vector<ScanNetwork>&) override { return ScanStatus::Running; }
    void stopScan() override {}
};

const std::string kToken = "a-unique-test-token-with-at-least-32-chars";

HttpRequest req(HttpMethod method, const std::string& path, const std::string& body = std::string()) {
    HttpRequest r;
    r.method = method;
    r.path = path;
    r.authorization = "Bearer " + kToken;
    r.origin = "http://192.168.4.1";
    r.host = "192.168.4.1";
    r.localApHost = true;
    r.body = body;
    r.contentLength = body.size();
    r.contentType = body.empty() ? "" : "application/json";
    return r;
}

const char* kV60 =
    "{\"id\":\"v60\",\"name\":\"V60 Cl\xc3\xa1ssico\",\"temperature_c\":70,"
    "\"stages\":[{\"volume_ml\":20,\"flow_ml_s\":4,\"wait_s\":2},{\"volume_ml\":25,\"flow_ml_s\":4,\"wait_s\":1}]}";

JsonValue parse(const HttpResponse& response) {
    JsonValue value;
    JsonLimits limits;
    limits.maxDepth = 6;
    limits.maxItems = 40;
    CHECK(parseJson(response.body, value, limits));
    return value;
}

struct Api {
    NullDriver driver;
    WifiManager wifi;
    WebServer web;
    MemoryFs fs;
    RecipeManager recipes;
    PlantSimulator plant;
    SafetyController safety;
    TemperatureController thermal;
    FlowController flow;
    BrewController brew;
    LoopMonitor loop;
    uint32_t now = 0;

    explicit Api(const RecipeLimits& limits = testLimits())
        : wifi(driver, "CoffeeMaker", "ap-password-unique"), web(wifi, kToken), recipes(fs, limits),
          safety(testSafety()), thermal(testThermal()), flow(testFlow()),
          brew(plant, plant, safety, thermal, flow, testTimings()) {
        CHECK(recipes.begin() == Result::Ok);
        recipes.setUsage(&brew);
        web.attach(&recipes, &brew, &loop);
    }
    HttpResponse call(const HttpRequest& r) { return web.handle(r); }
    void run(uint32_t ms) {
        for (uint32_t t = 0; t < ms; t += 100) {
            brew.tick(now);
            plant.advance(100);
            now += 100;
        }
    }
};

void testRecipeCrud() {
    Api api;
    CHECK(api.call(req(HttpMethod::Get, "/api/v1/recipes")).body.find("\"recipes\":[]") != std::string::npos);
    HttpResponse r = api.call(req(HttpMethod::Post, "/api/v1/recipes", kV60));
    CHECK(r.status == 201);
    CHECK(parse(r).find("stage_count")->number == 2);
    CHECK(api.call(req(HttpMethod::Post, "/api/v1/recipes", kV60)).status == 409);  // duplicidade

    // Validação por campo, sem ecoar a entrada.
    std::string invalid = kV60;
    invalid.replace(invalid.find("\"flow_ml_s\":4"), 13, "\"flow_ml_s\":99");
    invalid.replace(invalid.find("\"v60\""), 5, "\"v61\"");
    r = api.call(req(HttpMethod::Post, "/api/v1/recipes", invalid));
    CHECK(r.status == 422);
    JsonValue error = parse(r);
    CHECK(error.find("error")->find("field")->string == "stages[0].flow_ml_s");
    CHECK(error.find("error")->find("reason")->string == "range");
    CHECK(r.body.find("99") == std::string::npos);
    CHECK(api.call(req(HttpMethod::Post, "/api/v1/recipes", "{\"id\":")).status == 400);
    CHECK(api.call(req(HttpMethod::Post, "/api/v1/recipes", "{\"id\":\"a\",\"id\":\"b\"}")).status == 400);
    CHECK(api.call(req(HttpMethod::Post, "/api/v1/recipes", "{\"id\":\"sem-etapas\",\"name\":\"x\",\"temperature_c\":70,\"stages\":[]}")).status == 422);
    HttpRequest big = req(HttpMethod::Post, "/api/v1/recipes", std::string(1100, ' '));
    CHECK(api.call(big).status == 413);
    HttpRequest media = req(HttpMethod::Post, "/api/v1/recipes", kV60);
    media.contentType = "text/plain";
    CHECK(api.call(media).status == 415);
    HttpRequest noLength = req(HttpMethod::Post, "/api/v1/recipes", kV60);
    noLength.contentLengthPresent = false;
    noLength.contentLengthValid = false;
    CHECK(api.call(noLength).status == 400);

    // Consulta, edição e conflitos.
    CHECK(api.call(req(HttpMethod::Get, "/api/v1/recipes/v60")).status == 200);
    CHECK(api.call(req(HttpMethod::Get, "/api/v1/recipes/nao-existe")).status == 404);
    CHECK(api.call(req(HttpMethod::Get, "/api/v1/recipes/../x")).status == 404);
    std::string edited = kV60;
    edited.replace(edited.find("\"temperature_c\":70"), 18, "\"temperature_c\":72");
    r = api.call(req(HttpMethod::Put, "/api/v1/recipes/v60", edited));
    CHECK(r.status == 200 && parse(r).find("temperature_c")->number == 72);
    r = api.call(req(HttpMethod::Put, "/api/v1/recipes/outra", edited));
    CHECK(r.status == 422 && parse(r).find("error")->find("reason")->string == "mismatch");
    std::string missing = kV60;
    missing.replace(missing.find("\"v60\""), 5, "\"zz\"");
    CHECK(api.call(req(HttpMethod::Put, "/api/v1/recipes/zz", missing)).status == 404);
    CHECK(api.call(req(HttpMethod::Patch, "/api/v1/recipes/v60", edited)).status == 405);

    // Seleção.
    CHECK(api.call(req(HttpMethod::Get, "/api/v1/selection")).body == "{\"recipe_id\":null}");
    CHECK(api.call(req(HttpMethod::Put, "/api/v1/selection", "{\"recipe_id\":\"zz\"}")).status == 404);
    CHECK(api.call(req(HttpMethod::Put, "/api/v1/selection", "{\"other\":1}")).status == 400);
    CHECK(api.call(req(HttpMethod::Put, "/api/v1/selection", "{\"recipe_id\":\"v60\"}")).status == 200);
    CHECK(api.call(req(HttpMethod::Get, "/api/v1/selection")).body == "{\"recipe_id\":\"v60\"}");

    // Exclusão sem corpo (DELETE sem Content-Length) e persistência.
    HttpRequest del = req(HttpMethod::Delete, "/api/v1/recipes/v60");
    del.contentLengthPresent = false;
    del.contentLengthValid = false;
    CHECK(api.call(del).status == 200);
    CHECK(api.call(del).status == 404);
    CHECK(api.call(req(HttpMethod::Get, "/api/v1/selection")).body == "{\"recipe_id\":null}");

    // Sem autorização nenhuma rota de receita executa.
    HttpRequest unauth = req(HttpMethod::Post, "/api/v1/recipes", kV60);
    unauth.authorization.clear();
    CHECK(api.call(unauth).status == 401 && api.recipes.size() == 0);
    HttpRequest foreign = req(HttpMethod::Delete, "/api/v1/recipes/v60");
    foreign.origin = "http://evil.example";
    CHECK(api.call(foreign).status == 403);
}

void testLimitsNotConfigured() {
    Api api{RecipeLimits()};
    HttpResponse r = api.call(req(HttpMethod::Get, "/api/v1/limits"));
    CHECK(r.status == 200 && r.body.find("\"configured\":false") != std::string::npos);
    CHECK(api.call(req(HttpMethod::Post, "/api/v1/recipes", kV60)).status == 503);
}

void testStorageFailure() {
    Api api;
    api.fs.failAfterOps = 0;
    CHECK(api.call(req(HttpMethod::Post, "/api/v1/recipes", kV60)).status == 503);
    CHECK(api.recipes.size() == 0);
}

void testBrewApi() {
    Api api;
    CHECK(api.call(req(HttpMethod::Post, "/api/v1/recipes", kV60)).status == 201);
    api.run(200);

    HttpResponse r = api.call(req(HttpMethod::Get, "/api/v1/status"));
    JsonValue status = parse(r);
    CHECK(r.status == 200 && status.find("state")->string == "idle" && status.find("recipe_id")->isNull());
    // Todos os campos de RF04 presentes.
    const char* fields[] = {"state", "fault", "temperature_c", "target_temperature_c", "dispensed_ml",
                            "stage_volume_ml", "flow_ml_s", "stage_index", "stage_count", "progress", "sensors"};
    for (std::size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); ++i) CHECK(status.find(fields[i]) != nullptr);
    CHECK(status.find("loop") != nullptr);

    // Comandos via GET não existem.
    CHECK(api.call(req(HttpMethod::Get, "/api/v1/brew/start")).status == 405);
    // Sem seleção e sem recipe_id.
    CHECK(api.call(req(HttpMethod::Post, "/api/v1/brew/start", "{}")).status == 409);
    CHECK(api.call(req(HttpMethod::Post, "/api/v1/brew/start", "{\"recipe_id\":\"zz\"}")).status == 404);
    CHECK(api.call(req(HttpMethod::Post, "/api/v1/brew/start", "{\"recipe_id\":1}")).status == 400);
    // Início por recipe_id; início duplicado recusado.
    r = api.call(req(HttpMethod::Post, "/api/v1/brew/start", "{\"recipe_id\":\"v60\"}"));
    CHECK(r.status == 202 && parse(r).find("state")->string == "pre_check");
    CHECK(api.call(req(HttpMethod::Post, "/api/v1/brew/start", "{\"recipe_id\":\"v60\"}")).status == 409);
    // Receita em uso protegida.
    CHECK(api.call(req(HttpMethod::Delete, "/api/v1/recipes/v60")).status == 409);
    CHECK(api.call(req(HttpMethod::Put, "/api/v1/recipes/v60", kV60)).status == 409);

    api.run(60000);
    status = parse(api.call(req(HttpMethod::Get, "/api/v1/status")));
    const std::string state = status.find("state")->string;
    CHECK(state == "dispensing" || state == "waiting" || state == "heating");
    CHECK(status.find("temperature_c")->isNumber() && status.find("target_temperature_c")->number == 70);
    CHECK(status.find("stage_count")->number == 2);

    // Cancelamento autorizado desliga as saídas; repetição é idempotente.
    HttpRequest unauth = req(HttpMethod::Post, "/api/v1/brew/cancel");
    unauth.authorization = "Bearer errado";
    CHECK(api.call(unauth).status == 401 && api.brew.active());
    r = api.call(req(HttpMethod::Post, "/api/v1/brew/cancel"));
    CHECK(r.status == 200 && parse(r).find("state")->string == "cancelled" && !api.plant.anyOutputOn());
    CHECK(api.call(req(HttpMethod::Post, "/api/v1/brew/cancel", "{}")).status == 200);
    CHECK(api.call(req(HttpMethod::Post, "/api/v1/brew/cancel", "{\"x\":1}")).status == 400);
    r = api.call(req(HttpMethod::Post, "/api/v1/brew/acknowledge"));
    CHECK(r.status == 200 && parse(r).find("state")->string == "idle");
    CHECK(api.call(req(HttpMethod::Post, "/api/v1/brew/acknowledge")).status == 409);

    // Falha visível e reconhecimento recusado com causa presente.
    CHECK(api.call(req(HttpMethod::Put, "/api/v1/selection", "{\"recipe_id\":\"v60\"}")).status == 200);
    CHECK(api.call(req(HttpMethod::Post, "/api/v1/brew/start")).status == 202);  // usa a seleção
    api.run(2000);
    api.plant.temperatureDisconnected = true;
    api.run(300);
    status = parse(api.call(req(HttpMethod::Get, "/api/v1/status")));
    CHECK(status.find("state")->string == "error" && status.find("fault")->string == "sensor");
    CHECK(status.find("temperature_c")->isNull());  // leitura inválida nunca vira número
    CHECK(status.find("sensors")->find("temperature_valid")->type == JsonValue::Type::Bool);
    r = api.call(req(HttpMethod::Post, "/api/v1/brew/acknowledge"));
    CHECK(r.status == 409 && r.body.find("fault_active") != std::string::npos);
    api.plant.temperatureDisconnected = false;
    api.run(200);
    CHECK(api.call(req(HttpMethod::Post, "/api/v1/brew/acknowledge")).status == 200);
}

void testBrewLimitsNotConfigured() {
    Api api;
    CHECK(api.call(req(HttpMethod::Post, "/api/v1/recipes", kV60)).status == 201);
    // Mesmo catálogo, firmware sem limites aprovados: início bloqueado.
    RecipeManager locked(api.fs, RecipeLimits());
    CHECK(locked.begin() == Result::Ok);
    api.web.attach(&locked, &api.brew);
    HttpResponse r = api.call(req(HttpMethod::Post, "/api/v1/brew/start", "{\"recipe_id\":\"v60\"}"));
    CHECK(r.status == 503 && r.body.find("limits_not_configured") != std::string::npos);
}

void testHeaterPermission() {
    Api api;
    CHECK(api.call(req(HttpMethod::Post, "/api/v1/recipes", kV60)).status == 201);
    CHECK(api.call(req(HttpMethod::Post, "/api/v1/brew/heater", "{\"permitted\":\"sim\"}")).status == 400);
    CHECK(api.call(req(HttpMethod::Post, "/api/v1/brew/heater")).status == 400);  // corpo obrigatório
    HttpResponse r = api.call(req(HttpMethod::Post, "/api/v1/brew/heater", "{\"permitted\":false}"));
    CHECK(r.status == 200 && parse(r).find("heater_permitted")->type == JsonValue::Type::Bool &&
          !parse(r).find("heater_permitted")->boolean);
    CHECK(api.call(req(HttpMethod::Post, "/api/v1/brew/start", "{\"recipe_id\":\"v60\"}")).status == 202);
    CHECK(api.call(req(HttpMethod::Post, "/api/v1/brew/heater", "{\"permitted\":true}")).status == 409);
    HttpRequest unauth = req(HttpMethod::Post, "/api/v1/brew/heater", "{\"permitted\":true}");
    unauth.authorization.clear();
    CHECK(api.call(unauth).status == 401);
    CHECK(api.call(req(HttpMethod::Get, "/api/v1/brew/heater")).status == 405);
}

void testWithoutServices() {
    NullDriver driver;
    WifiManager wifi(driver, "CoffeeMaker", "ap-password-unique");
    WebServer web(wifi, kToken);
    CHECK(web.handle(req(HttpMethod::Get, "/api/v1/recipes")).status == 503);
    CHECK(web.handle(req(HttpMethod::Get, "/api/v1/status")).status == 503);
    CHECK(web.handle(req(HttpMethod::Post, "/api/v1/brew/cancel")).status == 503);
}

void testPreflightHasNoSideEffects() {
    Api api;
    CHECK(api.call(req(HttpMethod::Post, "/api/v1/recipes", kV60)).status == 201);
    CHECK(api.call(req(HttpMethod::Post, "/api/v1/brew/start", "{\"recipe_id\":\"v60\"}")).status == 202);
    // preflight() é chamado no RAW_START (antes do corpo) pelo adaptador ESP32.
    HttpRequest cancel = req(HttpMethod::Post, "/api/v1/brew/cancel");
    CHECK(api.web.preflight(cancel).status == 0 && api.brew.active());
    HttpRequest del = req(HttpMethod::Delete, "/api/v1/recipes/v60");
    CHECK(api.web.preflight(del).status == 0 && api.recipes.size() == 1);
    HttpRequest tooBig = req(HttpMethod::Put, "/api/v1/network/config");
    tooBig.contentLength = 4096;
    tooBig.contentType = "application/json";
    CHECK(api.web.preflight(tooBig).status == 413);
    CHECK(WebServer::maxBodyBytes("/api/v1/recipes/x") == WebServer::kMaxRecipeBodyBytes);
    CHECK(WebServer::maxBodyBytes("/api/v1/status") == 0);
}

} // namespace

int main() {
    testRecipeCrud();
    testLimitsNotConfigured();
    testStorageFailure();
    testBrewApi();
    testBrewLimitsNotConfigured();
    testHeaterPermission();
    testWithoutServices();
    testPreflightHasNoSideEffects();
    std::printf("API de receitas e preparo: OK\n");
    return 0;
}

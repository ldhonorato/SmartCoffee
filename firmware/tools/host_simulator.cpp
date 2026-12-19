// Simulador de bancada no computador: roda o firmware real (WebServer, receitas,
// BrewController, supervisor e controladores) contra a planta simulada e serve a
// interface web de firmware/data. Não usa ESP32 nem hardware.
//
//   sh scripts/run-simulator.sh            # http://127.0.0.1:8080/
//
// Parâmetros e limites são ILUSTRATIVOS (firmware/test/sim/Fixtures.h); não são
// valores aprovados para o protótipo. O tempo da planta é acelerado (SPEED).
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>

#include "coffee/core/BrewController.h"
#include "coffee/network/WebServer.h"
#include "coffee/services/RecipeManager.h"
#include "sim/Doubles.h"
#include "sim/Fixtures.h"
#include "sim/PlantSimulator.h"

using namespace coffee;
using namespace coffee::sim;

namespace {

const char* kToken = "simulador-token-de-desenvolvimento-0001";

// Rádio simulado: scan conclui após 1 s; "Casa" conecta com a senha "senha-casa".
struct FakeRadio : WifiDriver {
    uint32_t now = 0, scanAt = 0, staAt = 0;
    bool scanning = false, sta = false;
    NetworkConfig cfg;
    bool startAp(const std::string&, const std::string&) override { return true; }
    bool startSta(const NetworkConfig& c) override { cfg = c; sta = true; staAt = now; return true; }
    void stopSta() override { sta = false; }
    LinkStatus link() override {
        if (!sta || now - staAt < 1500) return LinkStatus::Pending;
        if (cfg.ssid != "Casa" && cfg.ssid != "Laboratorio") return LinkStatus::NotFound;
        if (cfg.ssid == "Casa" && cfg.password != "senha-casa") return LinkStatus::AuthFailed;
        return LinkStatus::Connected;
    }
    bool startScan() override { scanning = true; scanAt = now; return true; }
    ScanStatus pollScan(std::vector<ScanNetwork>& out) override {
        if (!scanning) return ScanStatus::Idle;
        if (now - scanAt < 1000) return ScanStatus::Running;
        scanning = false;
        out = {{"Casa", -48, true}, {"Laboratorio", -63, false}, {"Vizinho 5G", -82, true}};
        return ScanStatus::Done;
    }
    void stopScan() override { scanning = false; }
};

std::string lower(std::string s) {
    for (std::size_t i = 0; i < s.size(); ++i) s[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(s[i])));
    return s;
}

bool readFile(const std::string& path, std::string& out) {
    std::ifstream in(path.c_str(), std::ios::binary);
    if (!in) return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return true;
}

const char* reason(unsigned status) {
    switch (status) {
        case 200: return "OK"; case 201: return "Created"; case 202: return "Accepted";
        case 400: return "Bad Request"; case 401: return "Unauthorized"; case 403: return "Forbidden";
        case 404: return "Not Found"; case 405: return "Method Not Allowed"; case 409: return "Conflict";
        case 413: return "Payload Too Large"; case 415: return "Unsupported Media Type";
        case 422: return "Unprocessable Entity"; case 503: return "Service Unavailable";
    }
    return "Status";
}

void sendAll(int fd, const std::string& data) {
    std::size_t sent = 0;
    while (sent < data.size()) {
        const ssize_t n = ::send(fd, data.data() + sent, data.size() - sent, MSG_NOSIGNAL);
        if (n <= 0) return;
        sent += static_cast<std::size_t>(n);
    }
}

void respond(int fd, unsigned status, const std::string& type, const std::string& body) {
    std::ostringstream out;
    out << "HTTP/1.1 " << status << ' ' << reason(status) << "\r\nContent-Type: " << type
        << "\r\nContent-Length: " << body.size() << "\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n" << body;
    sendAll(fd, out.str());
}

} // namespace

int main(int argc, char** argv) {
    const int port = argc > 1 ? std::atoi(argv[1]) : 8080;
    const double speed = argc > 2 ? std::atof(argv[2]) : 10.0;
    const std::string dataDir = argc > 3 ? argv[3] : "firmware/data";

    FakeRadio radio;
    WifiManager wifi(radio, "CoffeeMaker-SIM", "senha-do-ap-simulado");
    wifi.begin();
    coffee::WebServer web(wifi, kToken);

    MemoryFs fs;
    RecipeManager recipes(fs, testLimits());
    recipes.begin();
    Recipe v60;
    v60.id = "v60-classico";
    v60.name = "V60 Cl\xc3\xa1ssico";
    v60.temperatureC = 93;
    v60.stageCount = 3;
    v60.stages[0].volumeMl = 50; v60.stages[0].flowMlS = 5; v60.stages[0].waitS = 30;
    v60.stages[1].volumeMl = 100; v60.stages[1].flowMlS = 7; v60.stages[1].waitS = 15;
    v60.stages[2].volumeMl = 150; v60.stages[2].flowMlS = 6; v60.stages[2].waitS = 0;
    recipes.create(v60);
    recipes.select(v60.id);

    PlantParameters plantParams;
    plantParams.heaterPowerCPerS = 1.5f;
    plantParams.flowAtFullDutyMlS = 10;
    plantParams.reservoirMl = 1500;
    PlantSimulator plant(plantParams);
    SafetyController safety(testSafety());
    TemperatureController thermal(testThermal());
    FlowController flow(testFlow());
    BrewController brew(plant, plant, safety, thermal, flow, testTimings());
    recipes.setUsage(&brew);
    LoopMonitor loop;
    web.attach(&recipes, &brew, &loop);

    const int server = ::socket(AF_INET, SOCK_STREAM, 0);
    int yes = 1;
    ::setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port));
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (::bind(server, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0 || ::listen(server, 8) != 0) {
        std::perror("bind/listen");
        return 1;
    }
    std::printf("SmartCoffee simulador: http://127.0.0.1:%d/  token: %s  (tempo %.0fx)\n", port, kToken, speed);
    std::printf("Rede simulada: 'Casa' (senha 'senha-casa'), 'Laboratorio' (aberta).\n");
    std::printf("Injeção de falhas: GET /sim/fault?name=no_water|sensor|stuck_pump|clear\n");
    std::fflush(stdout);

    const auto start = std::chrono::steady_clock::now();
    uint32_t simNow = 0;
    double simAccum = 0;
    auto last = start;

    for (;;) {
        pollfd p = {server, POLLIN, 0};
        ::poll(&p, 1, 20);

        // Avança a planta em passos de 100 ms de tempo simulado.
        const auto t = std::chrono::steady_clock::now();
        simAccum += std::chrono::duration<double, std::milli>(t - last).count() * speed;
        last = t;
        while (simAccum >= 100) {
            simAccum -= 100;
            loop.record(simNow * 1000u);
            brew.tick(simNow);
            plant.advance(100);
            radio.now = simNow;
            wifi.tick(simNow);
            NetworkConfig saved;
            wifi.takeConfigToPersist(saved);
            simNow += 100;
        }

        if (!(p.revents & POLLIN)) continue;
        const int client = ::accept(server, nullptr, nullptr);
        if (client < 0) continue;
        timeval tv = {2, 0};
        ::setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

        std::string raw;
        char buf[2048];
        std::size_t headerEnd = std::string::npos;
        while (headerEnd == std::string::npos && raw.size() < 16384) {
            const ssize_t n = ::recv(client, buf, sizeof(buf), 0);
            if (n <= 0) break;
            raw.append(buf, static_cast<std::size_t>(n));
            headerEnd = raw.find("\r\n\r\n");
        }
        if (headerEnd == std::string::npos) { ::close(client); continue; }

        std::istringstream head(raw.substr(0, headerEnd));
        std::string method, target, version, line;
        head >> method >> target >> version;
        std::getline(head, line);
        HttpRequest request;
        std::string contentLength;
        bool hasLength = false;
        while (std::getline(head, line)) {
            if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
            const std::size_t colon = line.find(':');
            if (colon == std::string::npos) continue;
            const std::string key = lower(line.substr(0, colon));
            std::string value = line.substr(colon + 1);
            while (!value.empty() && value[0] == ' ') value.erase(0, 1);
            if (key == "authorization") request.authorization = value;
            else if (key == "origin") request.origin = value;
            else if (key == "host") request.host = value;
            else if (key == "content-type") request.contentType = value;
            else if (key == "content-length") { contentLength = value; hasLength = true; }
        }
        std::size_t length = 0;
        request.contentLengthPresent = hasLength;
        request.contentLengthValid = hasLength && !contentLength.empty() &&
                                     contentLength.find_first_not_of("0123456789") == std::string::npos;
        if (request.contentLengthValid) length = std::strtoul(contentLength.c_str(), nullptr, 10);
        request.contentLength = length;
        std::string body = raw.substr(headerEnd + 4);
        while (body.size() < length && body.size() < 8192) {
            const ssize_t n = ::recv(client, buf, sizeof(buf), 0);
            if (n <= 0) break;
            body.append(buf, static_cast<std::size_t>(n));
        }
        request.body = body.substr(0, length);

        const std::size_t q = target.find('?');
        const std::string path = target.substr(0, q);
        const std::string query = q == std::string::npos ? "" : target.substr(q + 1);
        request.path = path;
        request.refreshScan = query.find("refresh=1") != std::string::npos;
        request.localApHost = true;  // o simulador atende somente em 127.0.0.1
        request.method = method == "GET" ? HttpMethod::Get : method == "POST" ? HttpMethod::Post :
                         method == "PUT" ? HttpMethod::Put : method == "PATCH" ? HttpMethod::Patch :
                         method == "DELETE" ? HttpMethod::Delete : HttpMethod::Other;

        if (path.compare(0, 5, "/api/") == 0) {
            const HttpResponse response = web.handle(request);
            respond(client, response.status, response.contentType, response.body);
        } else if (path == "/sim/fault" && method == "GET") {
            const std::string name = query.substr(query.find('=') + 1);
            plant.forceNoWater = name == "no_water";
            plant.temperatureDisconnected = name == "sensor";
            plant.pumpStuck = name == "stuck_pump";
            respond(client, 200, "application/json", "{\"fault_injected\":\"" + name + "\"}");
        } else if (method == "GET") {
            const std::string file = path == "/" ? "/index.html" : path;
            std::string content;
            const char* type = file.size() > 3 && file.compare(file.size() - 3, 3, ".js") == 0 ?
                               "application/javascript; charset=utf-8" :
                               file.size() > 4 && file.compare(file.size() - 4, 4, ".css") == 0 ?
                               "text/css; charset=utf-8" : "text/html; charset=utf-8";
            if ((file == "/index.html" || file == "/app.js" || file == "/recipes.js" || file == "/brew.js" ||
                 file == "/style.css") && readFile(dataDir + file, content))
                respond(client, 200, type, content);
            else
                respond(client, 404, "application/json", "{\"error\":{\"code\":\"not_found\"}}");
        } else {
            respond(client, 405, "application/json", "{\"error\":{\"code\":\"method_not_allowed\"}}");
        }
        ::close(client);
    }
}

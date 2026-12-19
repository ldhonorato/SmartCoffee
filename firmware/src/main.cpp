#include <Arduino.h>
#if __has_include("coffee/config/Secrets.h")
#include "coffee/config/Secrets.h"
#endif
#ifndef COFFEE_AP_PASSWORD
#define COFFEE_AP_PASSWORD ""
#endif
#ifndef COFFEE_WEB_TOKEN
#define COFFEE_WEB_TOKEN ""
#endif
#ifndef COFFEE_STA_SSID
#define COFFEE_STA_SSID ""
#endif
#ifndef COFFEE_STA_PASSWORD
#define COFFEE_STA_PASSWORD ""
#endif
#ifndef COFFEE_OTA_PASSWORD
#define COFFEE_OTA_PASSWORD ""
#endif
#include <AtualizadorOTA.h>
#include <cstring>
#include "coffee/config/AppConfig.h"
#include "coffee/config/BoardConfig.h"
#include "coffee/core/BrewController.h"
#include "coffee/drivers/Actuators.h"
#include "coffee/drivers/Esp32Ds18b20.h"
#include "coffee/drivers/Esp32Gpio.h"
#include "coffee/drivers/Sensors.h"
#include "coffee/control/SafetyController.h"
#include "coffee/control/TemperatureController.h"
#include "coffee/control/FlowController.h"
#include "coffee/network/WifiManager.h"
#include "coffee/network/Esp32WifiDriver.h"
#include "network/SerialConsole.h"
#include "coffee/network/WebServer.h"
#include "coffee/services/ConfigStore.h"
#include "coffee/services/Esp32Preferences.h"
#include "coffee/services/LittleFsRecipeStorage.h"
#include "coffee/services/RecipeManager.h"
#include "coffee/ui/LocalInterface.h"
#include "coffee/util/LoopMonitor.h"

// Ponto de composição (issues #31/#33). Ordem do laço cooperativo:
// sensores+segurança+controle (brew.tick) -> rede -> HTTP -> interface local.
// Nenhum atuador real é habilitado sem: pinos revisados em BoardConfig,
// COFFEE_ENABLE_ACTUATORS definido no build e parâmetros aprovados em
// Calibration.h. Sem isso o preparo falha de forma segura na pré-verificação.

namespace {
using namespace coffee;

constexpr const BoardConfig& board = kBoardConfig;

// Sem atuadores reais, a bomba nunca está ligada (vazão estimada = 0).
class NoPumpDuty final : public PumpDutySource {
public:
    float appliedPumpDuty() const override { return 0; }
};
PumpDutySource* pumpDuty = nullptr;

Esp32WifiDriver wifiDriver;
Esp32Preferences nvs;
ConfigStore configStore(nvs);
LittleFsRecipeStorage recipeStorage;
RecipeManager recipes(recipeStorage, appRecipeLimits());
SafetyController safety(appSafetyLimits());
TemperatureController thermal(appTemperatureTuning());
FlowController flowControl(appFlowTuning());
LoopMonitor loopMonitor;
AtualizadorOTA ota;
bool otaEnabled = false;

Sensors* sensors = nullptr;
Actuators* actuators = nullptr;
BrewController* brew = nullptr;
LocalInterface* localUi = nullptr;

WifiManager& wifi() {
    // Construído no primeiro uso, já com o core Arduino inicializado.
    static char ssid[24];
    snprintf(ssid, sizeof(ssid), "CoffeeMaker-%04X", static_cast<unsigned>(ESP.getEfuseMac() >> 32));
    static WifiManager manager(wifiDriver, ssid, COFFEE_AP_PASSWORD);
    return manager;
}

coffee::WebServer& webServer() {
    static coffee::WebServer server(wifi(), COFFEE_WEB_TOKEN);
    return server;
}

Actuators& makeActuators() {
#if defined(COFFEE_ENABLE_ACTUATORS)
    if (board.heater != kUnassignedPin && board.pump != kUnassignedPin) {
        static Esp32DigitalOutput heaterPin(board.heater, !board.heaterActiveHigh);
        static Esp32LedcPwm pumpPwm(board.pump, 0, board.pumpActiveHigh);
        ActuatorConfig config;
        config.heaterActiveHigh = board.heaterActiveHigh;
        config.pumpActiveHigh = board.pumpActiveHigh;
        static GpioActuators real(heaterPin, pumpPwm, config);
        real.begin();
        pumpDuty = &real;
        return real;
    }
#endif
    // Inerte: recusa arm()/comandos; o preparo termina em falha de atuador.
    static NoPumpDuty none;
    pumpDuty = &none;
    static SimulatedActuators inert;
    return inert;
}

Sensors& makeSensors() {
    if (board.temperature != kUnassignedPin && board.flow == kUnassignedPin &&
        board.waterLevel == kUnassignedPin) {
        // Protótipo: DS18B20 + vazão estimada pelo modelo da bomba, sem nível.
        static Esp32Ds18b20Probe probe(board.temperature);
        probe.begin();
        Serial.printf("DS18B20 encontrados: %u\n", static_cast<unsigned>(probe.devices()));
        TemperatureChannelConfig tc;
        tc.rejectSentinels = true;
        static TemperatureChannel temperature(probe, tc);
        static EstimatedFlowChannel flow(*pumpDuty, appPumpFlowModel());
        static EstimatedSensors estimated(temperature, flow);
        return estimated;
    }
    static SimulatedSensors inert;  // leitura inválida: supervisor bloqueia
    return inert;
}

LocalInterface& makeLocalUi() {
    if (board.networkReset != kUnassignedPin) {
        static Esp32DigitalInput button(board.networkReset, board.buttonPressedLow ? INPUT_PULLUP : INPUT);
        DigitalOutput* led = nullptr;
        if (board.statusLed != kUnassignedPin) {
            static Esp32DigitalOutput ledPin(board.statusLed, !board.ledActiveHigh);
            led = &ledPin;
        }
        LocalInterfaceConfig config;
        config.pressedLevel = !board.buttonPressedLow;
        config.ledActiveLevel = board.ledActiveHigh;
        static LocalInterface ui(&button, led, config);
        return ui;
    }
    static LocalInterface none;
    return none;
}

// Gravação de firmware pela rede (ArduinoOTA via AtualizadorOTA). Só atende
// com senha própria (>= 8 caracteres) e fora de preparo; ao iniciar, desliga
// as saídas. Use o ambiente [env:ota] (ota.ini) no PlatformIO.
void beginOta() {
    if (std::strlen(COFFEE_OTA_PASSWORD) < 8) {
        Serial.println("OTA desativado: defina COFFEE_OTA_PASSWORD (>= 8 caracteres) em Secrets.h.");
        return;
    }
    static char hostname[24];
    snprintf(hostname, sizeof(hostname), "coffeemaker-%04x", static_cast<unsigned>(ESP.getEfuseMac() >> 32));
    ota.aoIniciar([]() {
        if (brew) brew->cancel();
        if (actuators) actuators->allOff();
        Serial.println("[OTA] Recebendo atualizacao; saidas desligadas.");
    });
    ota.aoProgresso([](uint8_t pct) {
        static uint8_t last = 255;
        if (pct / 10 != last / 10 || last == 255) Serial.printf("[OTA] %u%%\n", pct);
        last = pct;
    });
    ota.aoFinalizar([]() { Serial.println("[OTA] Concluido; reiniciando."); });
    ota.aoErro([](int code, const char*) { Serial.printf("[OTA] Falha (%d).\n", code); });
    otaEnabled = ota.beginLocal(hostname, COFFEE_OTA_PASSWORD);
    if (otaEnabled) Serial.printf("OTA ativo: %s (AP 192.168.4.1 ou IP da rede, porta 3232).\n", hostname);
}

void reportStaIp() {
    static bool wasConnected = false;
    const bool connected = wifi().state() == StaState::Connected;
    if (connected && !wasConnected)
        Serial.printf("Wi-Fi conectado. IP: %s  (pagina: http://%s/ se liberada na rede local)\n",
                      WiFi.localIP().toString().c_str(), WiFi.localIP().toString().c_str());
    wasConnected = connected;
}

void handleLocalEvent(ButtonEvent event) {
    if (event == ButtonEvent::LongPress) {
        // Reset físico (RF01): apaga somente a rede; receitas ficam no LittleFS.
        // Botão D27 segurado 5 s: rede "de fábrica" (receitas preservadas).
        configStore.markInitialNetworkUsed();
        const Result result = configStore.resetNetwork();
        wifi().forget();
        Serial.println(result == Result::Ok ?
            "Reset de rede: conecte-se ao AP CoffeeMaker e abra http://192.168.4.1/ para escolher a nova rede." :
            "Falha ao apagar a rede salva.");
    } else if (event == ButtonEvent::ShortPress) {
        if (brew->active()) brew->cancel();
        else brew->acknowledge();
    }
}
} // namespace

void setup() {
    // Primeiro: saídas no estado inativo (a garantia elétrica é do hardware).
    actuators = &makeActuators();
    actuators->allOff();
    Serial.begin(115200);
    Serial.println("CoffeeMaker: saidas desligadas; aquecimento so com permissao no aplicativo.");
    if (!appRecipeLimits().configured)
        Serial.println("AVISO: limites/calibracao nao aprovados (Calibration.h) - preparo bloqueado.");

    sensors = &makeSensors();
    static BrewController brewController(*sensors, *actuators, safety, thermal, flowControl, appBrewTimings());
    brew = &brewController;
    // Aquecimento só com permissão explícita no aplicativo, a cada boot.
    brew->setHeaterPermitted(false);
    localUi = &makeLocalUi();
    localUi->begin();

    if (wifi().begin() != Result::Ok) {
        Serial.println("AP desativado: verifique coffee/config/Secrets.h.");
    } else {
        if (webServer().begin() != Result::Ok)
            Serial.println("Servidor web desativado: configure COFFEE_WEB_TOKEN e LittleFS.");
        beginOta();
    }

    // LittleFS já foi montado pelo WebServer; sem ele as receitas ficam indisponíveis.
    const Result catalog = recipes.begin();
    if (catalog != Result::Ok) Serial.println("Catalogo de receitas corrompido: iniciado vazio.");
    recipes.setUsage(brew);
    webServer().attach(&recipes, brew, &loopMonitor);
#if defined(COFFEE_WEB_ALLOW_STA)
    webServer().allowStationAccess(true);
    Serial.println("AVISO: interface web liberada tambem na rede local (bancada).");
#endif

    NetworkConfig saved;
    const Result stored = configStore.load(saved);
    if (stored == Result::Ok) {
        wifi().connect(saved, true);
        if (!configStore.initialNetworkUsed()) configStore.markInitialNetworkUsed();
    } else {
        if (stored == Result::Failed) {
            Serial.println("Configuracao de rede invalida/corrompida: descartada, modo AP.");
            configStore.resetNetwork();
        }
        // Rede inicial opcional de Secrets.h (bancada); gravada na NVS ao conectar.
        NetworkConfig initial;
        initial.ssid = COFFEE_STA_SSID;
        initial.password = COFFEE_STA_PASSWORD;
        if (!initial.ssid.empty() && !configStore.initialNetworkUsed()) {
            configStore.markInitialNetworkUsed();  // nunca reaplicada após um reset
            if (wifi().connect(initial) != Result::Ok)
                Serial.println("Rede inicial de Secrets.h invalida (SSID 1-32, senha vazia ou 8-63).");
        }
    }
}

void loop() {
    const uint32_t now = millis();
    loopMonitor.record(micros());
    brew->tick(now);  // preparo não depende da rede
    wifi().tick(now);
    NetworkConfig toPersist;
    if (wifi().takeConfigToPersist(toPersist) && configStore.save(toPersist) != Result::Ok)
        Serial.println("Falha ao gravar a rede na NVS.");
    reportStaIp();
    webServer().tick(now);
    // OTA só é atendido fora de preparo (a transferência bloqueia o laço).
    if (otaEnabled && !brew->active()) ota.atualizar();
    handleLocalEvent(localUi->tick(now));
    localUi->setIndication(indicationFor(brew->status().state, wifi().state()));
    serialConsoleTick(wifi());
    // Não adicionar delay(): o orçamento temporal é medido por loopMonitor (#33).
}

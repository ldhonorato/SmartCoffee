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
#include "coffee/config/BoardConfig.h"
#include "coffee/core/BrewController.h"
#include "coffee/drivers/Actuators.h"
#include "coffee/drivers/Sensors.h"
#include "coffee/control/SafetyController.h"
#include "coffee/control/TemperatureController.h"
#include "coffee/control/FlowController.h"
#include "coffee/network/WifiManager.h"
#include "coffee/network/Esp32WifiDriver.h"
#include "network/SerialConsole.h"
#include "coffee/network/WebServer.h"
#include "coffee/services/ConfigStore.h"
#include "coffee/services/RecipeManager.h"
#include "coffee/ui/LocalInterface.h"

namespace {
coffee::SimulatedActuators actuators;
coffee::BrewController brew;
coffee::Esp32WifiDriver wifiDriver;
coffee::ConfigStore configStore;

coffee::WifiManager& wifi() {
    // Construído no primeiro uso, já com o core Arduino inicializado.
    static char ssid[24];
    snprintf(ssid, sizeof(ssid), "CoffeeMaker-%04X", static_cast<unsigned>(ESP.getEfuseMac() >> 32));
    static coffee::WifiManager manager(wifiDriver, ssid, COFFEE_AP_PASSWORD);
    return manager;
}

coffee::WebServer& webServer() {
    static coffee::WebServer server(wifi(), COFFEE_WEB_TOKEN);
    return server;
}
}
void setup() {
    actuators.allOff(); // Simulação sem GPIO; não garante segurança elétrica do hardware real.
    Serial.begin(115200);
    Serial.println("CoffeeMaker: estrutura didatica inerte; preparo nao implementado.");
    if (wifi().begin() != coffee::Result::Ok) {
        Serial.println("AP desativado: verifique coffee/config/Secrets.h.");
    } else if (webServer().begin() != coffee::Result::Ok) {
        Serial.println("Servidor web desativado: configure COFFEE_WEB_TOKEN e LittleFS.");
    }
    coffee::NetworkConfig saved;
    if (configStore.load(saved) == coffee::Result::Ok) wifi().connect(saved);  // issue #10
}
void loop() {
    brew.tick(millis());
    wifi().tick(millis());
    webServer().tick(millis());
    serialConsoleTick(wifi(), configStore);
    // TODO: integrar ticks curtos de sensores, segurança, controle e interface.
    // Nenhum atuador é habilitado nesta base. Não adicionar delay() ao preparo.
}

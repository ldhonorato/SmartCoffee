#include <Arduino.h>
#include "coffee/config/BoardConfig.h"
#include "coffee/core/BrewController.h"
#include "coffee/drivers/Actuators.h"
#include "coffee/drivers/Sensors.h"
#include "coffee/control/SafetyController.h"
#include "coffee/control/TemperatureController.h"
#include "coffee/control/FlowController.h"
#include "coffee/network/WifiManager.h"
#include "coffee/network/WebServer.h"
#include "coffee/services/ConfigStore.h"
#include "coffee/services/RecipeManager.h"
#include "coffee/ui/LocalInterface.h"

namespace {
coffee::SimulatedActuators actuators;
coffee::BrewController brew;
}
void setup() {
    actuators.allOff(); // Simulação sem GPIO; não garante segurança elétrica do hardware real.
    Serial.begin(115200);
    Serial.println("CoffeeMaker: estrutura didatica inerte; preparo nao implementado.");
}
void loop() {
    brew.tick(millis());
    // TODO: integrar ticks curtos de sensores, segurança, controle, rede e interface.
    // Nenhum atuador é habilitado nesta base. Não adicionar delay() ao preparo.
}

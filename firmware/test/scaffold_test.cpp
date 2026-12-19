// Contratos da base: todos os headers compilam juntos e os padrões são inertes
// (limites não aprovados, simulação sem acionamento, pinos não atribuídos).
#include <cassert>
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
int main() {
    using namespace coffee;
    SimulatedSensors sensors;
    SimulatedActuators actuators;
    SafetyController safety;  // sem limites aprovados
    TemperatureController thermal;
    FlowController flow;
    BrewController brew(sensors, actuators, safety, thermal, flow);
    Recipe recipe;
    assert(!sensors.read(0).valid);
    assert(safety.evaluate(sensors.read(0), 0) == Result::Unsafe);
    assert(actuators.setHeater(1) == Result::NotImplemented);
    assert(actuators.setPump(1) == Result::NotImplemented);
    assert(brew.start(recipe, RecipeLimits()) == Result::Unsafe);  // limites não configurados
    brew.tick(0xffffffffu);
    brew.tick(0);
    assert(brew.status().state == BrewState::Idle);
    assert(brew.status().fault == Fault::None);
    float duty = 1;
    assert(thermal.update(90, sensors.read(0), 0, duty) != Result::Ok && duty == 0);
    duty = 1;
    assert(flow.update(Stage{}, sensors.read(0), 0, duty) != Result::Ok && duty == 0);
    assert(boardConfigValid(BoardConfig{}) && BoardConfig{}.flow == kUnassignedPin);
    assert(!RecipeLimits().configured && !SafetyLimits().configured);
    assert(!TemperatureTuning().configured && !FlowTuning().configured);
    assert(LocalInterface().begin() == Result::NotImplemented);
    return 0;
}

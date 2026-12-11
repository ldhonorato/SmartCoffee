#pragma once
namespace coffee {
// Nenhum GPIO pode ser utilizado antes da revisão do esquema elétrico.
constexpr int kUnassignedPin = -1;
struct BoardConfig {
    int heater = kUnassignedPin;
    int pump = kUnassignedPin;
    int temperature = kUnassignedPin;
    int flow = kUnassignedPin;
    int waterLevel = kUnassignedPin;
    int networkReset = kUnassignedPin;
};
// TODO: documentar polaridades, interfaces e componentes antes de criar driver real.
}

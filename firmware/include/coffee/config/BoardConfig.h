#pragma once
namespace coffee {
// Nenhum GPIO pode ser utilizado antes da revisão do esquema elétrico (#3/#5).
// Pinagem, polaridades e componentes: hardware/interfaces.md.
constexpr int kUnassignedPin = -1;
// Pinagem do protótipo informada pela equipe em 18/12/2026 (ESP32 DevKit v1):
// DS18B20 no GPIO4, bomba (MOSFET, PWM) no GPIO14, resistência (SSR/MOSFET) no
// GPIO25 (movida do GPIO12, pino de strapping), botão no GPIO27 (para o GND).
// Sem sensores de nível e de vazão. Revisar com o esquema (#3/#5).
struct BoardConfig {
    int heater = 25;
    int pump = 14;
    int temperature = 4;
    int flow = kUnassignedPin;
    int waterLevel = kUnassignedPin;
    int networkReset = 27;               // botão local (#14)
    int statusLed = kUnassignedPin;      // indicação local (#14)
    // Polaridades lógicas (true = nível alto ativo). Confirmar no esquema.
    bool heaterActiveHigh = true;
    bool pumpActiveHigh = true;
    bool waterPresentHigh = true;
    bool buttonPressedLow = true;        // botão para GND com pull-up
    bool ledActiveHigh = true;
};

// Regras do ESP32 clássico (ESP32-D0WD, módulo WROOM-32) para revisão de pinos.
// GPIO 6-11: flash SPI; 34-39: somente entrada e sem pull-up/pull-down internos;
// 0, 2, 5, 12, 15: strapping (nível no boot altera modo/tensão da flash; 12 é o
// mais crítico); 1/3: UART0 do console. Saídas de potência não devem usar pinos
// de strapping nem pinos que pulsam no boot.
constexpr bool boardPinExists(int pin) {
    return pin >= 0 && pin <= 39 && pin != 20 && pin != 24 && !(pin >= 28 && pin <= 31);
}
constexpr bool boardPinIsFlash(int pin) { return pin >= 6 && pin <= 11; }
constexpr bool boardPinInputOnly(int pin) { return pin >= 34 && pin <= 39; }
constexpr bool boardPinStrapping(int pin) {
    return pin == 0 || pin == 2 || pin == 5 || pin == 12 || pin == 15;
}
constexpr bool boardPinUart0(int pin) { return pin == 1 || pin == 3; }
// Saída de atuador: existe, não é flash, não é somente entrada, não é strapping nem UART0.
constexpr bool boardOutputPinAllowed(int pin) {
    return boardPinExists(pin) && !boardPinIsFlash(pin) && !boardPinInputOnly(pin) &&
           !boardPinStrapping(pin) && !boardPinUart0(pin);
}
// Entrada: existe, não é flash nem UART0. Pinos 34-39 exigem pull externo.
constexpr bool boardInputPinAllowed(int pin) {
    return boardPinExists(pin) && !boardPinIsFlash(pin) && !boardPinUart0(pin);
}
constexpr bool boardPinUnassignedOr(bool allowed, int pin) { return pin == kUnassignedPin || allowed; }

// Verificação em compilação da pinagem padrão (todos não atribuídos por ora).
constexpr bool boardConfigValid(const BoardConfig& c) {
    return boardPinUnassignedOr(boardOutputPinAllowed(c.heater), c.heater) &&
           boardPinUnassignedOr(boardOutputPinAllowed(c.pump), c.pump) &&
           boardPinUnassignedOr(boardInputPinAllowed(c.temperature), c.temperature) &&
           boardPinUnassignedOr(boardInputPinAllowed(c.flow), c.flow) &&
           boardPinUnassignedOr(boardInputPinAllowed(c.waterLevel), c.waterLevel) &&
           boardPinUnassignedOr(boardInputPinAllowed(c.networkReset) && !boardPinStrapping(c.networkReset), c.networkReset) &&
           boardPinUnassignedOr(boardOutputPinAllowed(c.statusLed), c.statusLed);
}
constexpr BoardConfig kBoardConfig{};
static_assert(boardConfigValid(kBoardConfig), "Pinagem viola restricoes do ESP32 (ver BoardConfig.h)");
}

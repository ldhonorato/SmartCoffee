#pragma once
#include "coffee/drivers/Gpio.h"
#include "coffee/models/Types.h"
#include "coffee/network/WifiManager.h"
#include "coffee/util/LoopMonitor.h"

namespace coffee {

// Interface física mínima (RF01/RF04 / issue #14): um botão e um LED.
//  - pressão curta (< longPressMs): cancela preparo ativo ou reconhece
//    Completed/Cancelled/Error (o reconhecimento de falha ainda exige causa ausente);
//  - pressão longa (>= longPressMs, padrão 5 s): apaga SOMENTE a rede salva e
//    volta ao modo de configuração (AP). Receitas não são afetadas.
enum class ButtonEvent { None, ShortPress, LongPress };
enum class IndicatorPattern { Off, Solid, SlowBlink, FastBlink };

struct LocalInterfaceConfig {
    uint32_t debounceMs = 50;
    uint32_t longPressMs = 5000;
    bool pressedLevel = false;    // botão para GND com pull-up
    bool ledActiveLevel = true;
    uint32_t slowBlinkMs = 1000;  // período completo
    uint32_t fastBlinkMs = 250;
};

// Tabela de indicação: falha = pisca rápido; preparo ativo = aceso;
// Completed/Cancelled aguardando reconhecimento = pisca lento;
// ocioso sem STA conectada (modo configuração) = pisca lento; ocioso conectado = apagado.
IndicatorPattern indicationFor(BrewState state, StaState network);

class LocalInterface {
public:
    LocalInterface() {}
    LocalInterface(DigitalInput* button, DigitalOutput* led, const LocalInterfaceConfig& config = LocalInterfaceConfig())
        : button_(button), led_(led), config_(config), debounce_(config.debounceMs) {}

    // NotImplemented quando nenhum botão foi atribuído (pinagem pendente em #3).
    Result begin();
    // Sem espera; deve ser chamado a cada iteração do laço.
    ButtonEvent tick(uint32_t nowMs);
    void setIndication(IndicatorPattern pattern) { pattern_ = pattern; }
    bool ledLevel() const { return ledOn_; }

private:
    DigitalInput* button_ = nullptr;
    DigitalOutput* led_ = nullptr;
    LocalInterfaceConfig config_;
    Debouncer debounce_;
    bool begun_ = false;
    bool pressed_ = false;
    bool longFired_ = false;
    bool armed_ = false;  // só aceita pressões iniciadas após o boot
    uint32_t pressedSinceMs_ = 0;
    IndicatorPattern pattern_ = IndicatorPattern::Off;
    bool ledOn_ = false;
};

} // namespace coffee

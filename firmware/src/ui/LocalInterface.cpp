#include "coffee/ui/LocalInterface.h"

namespace coffee {

IndicatorPattern indicationFor(BrewState state, StaState network) {
    switch (state) {
        case BrewState::Error: return IndicatorPattern::FastBlink;
        case BrewState::PreCheck:
        case BrewState::Heating:
        case BrewState::Dispensing:
        case BrewState::Waiting: return IndicatorPattern::Solid;
        case BrewState::Completed:
        case BrewState::Cancelled: return IndicatorPattern::SlowBlink;
        case BrewState::Idle: break;
    }
    return network == StaState::Connected ? IndicatorPattern::Off : IndicatorPattern::SlowBlink;
}

Result LocalInterface::begin() {
    if (!button_) return Result::NotImplemented;
    begun_ = true;
    if (led_) led_->write(!config_.ledActiveLevel);
    return Result::Ok;
}

ButtonEvent LocalInterface::tick(uint32_t nowMs) {
    ButtonEvent event = ButtonEvent::None;
    if (begun_ && button_) {
        const bool raw = button_->read() == config_.pressedLevel;
        const bool pressed = debounce_.update(raw, nowMs);
        if (debounce_.settled()) {
            // Botão já pressionado no boot (ex.: preso) não gera evento até ser solto.
            if (!armed_) {
                if (!pressed) armed_ = true;
            } else if (pressed && !pressed_) {
                pressedSinceMs_ = nowMs;
                longFired_ = false;
            } else if (pressed && pressed_ && !longFired_ &&
                       static_cast<uint32_t>(nowMs - pressedSinceMs_) >= config_.longPressMs) {
                longFired_ = true;
                event = ButtonEvent::LongPress;
            } else if (!pressed && pressed_ && !longFired_) {
                event = ButtonEvent::ShortPress;
            }
            pressed_ = armed_ && pressed;
        }
    }

    if (led_) {
        bool on = false;
        switch (pattern_) {
            case IndicatorPattern::Off: on = false; break;
            case IndicatorPattern::Solid: on = true; break;
            case IndicatorPattern::SlowBlink:
                on = (nowMs % (config_.slowBlinkMs ? config_.slowBlinkMs : 1)) < config_.slowBlinkMs / 2; break;
            case IndicatorPattern::FastBlink:
                on = (nowMs % (config_.fastBlinkMs ? config_.fastBlinkMs : 1)) < config_.fastBlinkMs / 2; break;
        }
        if (on != ledOn_ || !begun_) {
            ledOn_ = on;
            led_->write(on ? config_.ledActiveLevel : !config_.ledActiveLevel);
        }
    }
    return event;
}

} // namespace coffee

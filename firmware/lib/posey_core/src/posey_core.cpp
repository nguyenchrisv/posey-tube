#include "posey_core.h"

#include <stdexcept>

namespace posey {
namespace {

std::string numbered(const char *prefix, size_t index, const char *suffix = "") {
    return std::string(prefix) + std::to_string(index + 1) + suffix;
}

}  // namespace

const char *ToggleState::sourceName() const {
    return source == Source::Key ? "key" : "api";
}

Core::Core() {
    pin_enabled_.fill(true);
    led_modes_.fill(LedMode::Press);
    for (size_t i = 0; i < kToggleCount; ++i) {
        toggles_[i].name = numbered("key", i);
        toggles_[i].label = numbered("Key ", i);
        pins_[i].name = numbered("key", i, "_sw");
        pins_[i].label = numbered("Key ", i, " switch");
        pins_[i].is_input = true;
        pins_[i + kToggleCount].name = numbered("key", i, "_led");
        pins_[i + kToggleCount].label = numbered("Key ", i, " LED");
        pins_[i + kToggleCount].indicator = true;
    }
}

void Core::setLedMode(size_t index, LedMode mode) {
    led_modes_.at(index) = mode;
}

void Core::begin(const Snapshot *saved, bool watchdog_reset,
                 const std::string &since) {
    suppress_indicators_ = watchdog_reset;
    for (size_t i = 0; i < kToggleCount; ++i) {
        toggles_[i].pressed = false;
        if (saved != nullptr) {
            toggles_[i].value = saved->toggles[i].value;
            toggles_[i].since = saved->toggles[i].since;
            toggles_[i].flips = saved->toggles[i].flips;
            toggles_[i].source = saved->toggles[i].source;
        } else {
            toggles_[i].since = since;
        }
        debounce_[i] = Debounce{};
    }
    if (saved != nullptr) {
        pin_enabled_ = saved->pin_enabled;
        version_ = saved->version;
    }
    for (size_t i = 0; i < kPinCount; ++i) {
        pins_[i].enabled = pin_enabled_[i];
        pins_[i].since = since;
    }
}

void Core::tick(uint32_t now_ms,
                const std::array<bool, kToggleCount> &raw_pressed,
                const std::string &since) {
    for (size_t i = 0; i < kToggleCount; ++i) {
        auto &state = debounce_[i];
        if (!state.initialized) {
            state.initialized = true;
            state.candidate = raw_pressed[i];
            state.pressed = false;
            state.suppress_flip = raw_pressed[i];
            state.candidate_since = now_ms;
            toggles_[i].pressed = false;
            pins_[i].since = since;
            pins_[i + kToggleCount].since = since;
            continue;
        }

        if (raw_pressed[i] != state.candidate) {
            state.candidate = raw_pressed[i];
            state.candidate_since = now_ms;
        }
        if (state.pressed == state.candidate ||
            static_cast<uint32_t>(now_ms - state.candidate_since) < 50) {
            continue;
        }

        const bool old_led = led(i);
        state.pressed = state.candidate;
        toggles_[i].pressed = state.pressed;
        pins_[i].since = since;
        if (state.pressed && pin_enabled_[i] && !state.suppress_flip) {
            flipToggle(i, Source::Key, since);
        }
        if (!state.pressed) {
            state.suppress_flip = false;
        }
        if (old_led != led(i)) {
            pins_[i + kToggleCount].since = since;
        }
    }
}

bool Core::setToggleValue(size_t index, bool value, Source source,
                          const std::string &since) {
    auto &state = toggles_.at(index);
    if (state.value == value) {
        return false;
    }
    const bool old_led = led(index);
    state.value = value;
    state.since = since;
    state.source = source;
    ++state.flips;
    ++version_;
    if (old_led != led(index)) {
        pins_[index + kToggleCount].since = since;
    }
    return true;
}

bool Core::flipToggle(size_t index, Source source,
                      const std::string &since) {
    return setToggleValue(index, !toggle(index).value, source, since);
}

bool Core::setPinEnabled(size_t index, bool enabled,
                         const std::string &since) {
    if (pin_enabled_.at(index) == enabled) {
        return false;
    }
    pin_enabled_[index] = enabled;
    pins_[index].enabled = enabled;
    pins_[index].since = since;
    return true;
}

void Core::allOff() {
    // There are no load outputs in the four-key configuration. Indicators
    // intentionally remain under toggle control and toggle values persist.
}

const ToggleState &Core::toggle(size_t index) const {
    return toggles_.at(index);
}

PinState Core::pin(size_t index) const {
    PinState result = pins_.at(index);
    result.enabled = pin_enabled_[index];
    if (index < kToggleCount) {
        result.on = debounce_[index].pressed;
    } else {
        result.on = led(index - kToggleCount);
    }
    return result;
}

bool Core::led(size_t index) const {
    const auto &mode = led_modes_.at(index);
    if (suppress_indicators_ || !pin_enabled_[index + kToggleCount]) {
        return false;
    }
    return mode == LedMode::Press ? debounce_[index].pressed
                                  : toggles_[index].value;
}

Snapshot Core::snapshot() const {
    Snapshot result;
    result.toggles = toggles_;
    result.pin_enabled = pin_enabled_;
    result.version = version_;
    return result;
}

}  // namespace posey

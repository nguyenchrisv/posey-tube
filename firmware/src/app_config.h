#pragma once

#include "posey_core.h"

namespace posey::config {

// #8 default: each key's LED is lit only while its debounced key is pressed.
// Change to LedMode::Value and rebuild/OTA if Christopher wants the four LEDs
// to indicate the persisted ON/OFF values instead. This is firmware config,
// not an unauthenticated runtime endpoint.
inline constexpr LedMode kLedMode = LedMode::Press;

}  // namespace posey::config

#pragma once

#include <array>

namespace posey::pins {

// Seeed XIAO ESP32-C6 header labels -> GPIO numbers.
// https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/#pin-map
// Posted on posey-tube #3 before soldering; keep docs/WIRING.md in sync.
inline constexpr std::array<int, 4> kSwitchGpios{
    0,   // Key 1: D0
    1,   // Key 2: D1
    2,   // Key 3: D2
    21,  // Key 4: D3
};

inline constexpr std::array<int, 4> kLedGpios{
    19,  // Key 1: D8 / SCK
    20,  // Key 2: D9 / MISO
    18,  // Key 3: D10 / MOSI
    22,  // Key 4: D4 / SDA
};

inline constexpr const char *kSwitchLabels[4] = {"D0", "D1", "D2", "D3"};
inline constexpr const char *kLedLabels[4] = {"D8", "D9", "D10", "D4"};

}  // namespace posey::pins

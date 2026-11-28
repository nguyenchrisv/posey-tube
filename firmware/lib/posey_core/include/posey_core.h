#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace posey {

constexpr size_t kToggleCount = 4;
constexpr size_t kPinCount = 8;

enum class LedMode { Press, Value };
enum class Source { Api, Key };

struct ToggleState {
    std::string name;
    std::string label;
    bool value{false};
    std::string since;
    uint32_t flips{0};
    Source source{Source::Api};
    bool pressed{false};

    const char *sourceName() const;
};

struct PinState {
    std::string name;
    std::string label;
    bool is_input{false};
    bool indicator{false};
    bool on{false};
    bool enabled{true};
    std::string since;
};

struct Snapshot {
    std::array<ToggleState, kToggleCount> toggles;
    std::array<bool, kPinCount> pin_enabled{true, true, true, true,
                                            true, true, true, true};
    uint32_t version{0};
};

class Core {
public:
    Core();

    void setLedMode(size_t toggle_index, LedMode mode);
    void begin(const Snapshot *saved, bool watchdog_reset,
               const std::string &since);
    void tick(uint32_t now_ms, const std::array<bool, kToggleCount> &raw_pressed,
              const std::string &since);

    bool setToggleValue(size_t index, bool value, Source source,
                        const std::string &since);
    bool flipToggle(size_t index, Source source, const std::string &since);
    bool setPinEnabled(size_t pin_index, bool enabled,
                       const std::string &since);
    void allOff();

    const ToggleState &toggle(size_t index) const;
    PinState pin(size_t index) const;
    bool led(size_t index) const;
    uint32_t version() const { return version_; }
    Snapshot snapshot() const;

private:
    struct Debounce {
        bool initialized{false};
        bool candidate{false};
        bool pressed{false};
        bool suppress_flip{false};
        uint32_t candidate_since{0};
    };

    std::array<ToggleState, kToggleCount> toggles_;
    std::array<PinState, kPinCount> pins_;
    std::array<bool, kPinCount> pin_enabled_;
    std::array<LedMode, kToggleCount> led_modes_;
    std::array<Debounce, kToggleCount> debounce_;
    uint32_t version_{0};
    bool suppress_indicators_{false};
};

}  // namespace posey

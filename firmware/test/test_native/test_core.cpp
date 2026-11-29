#include <unity.h>

#include <array>
#include <string>

#include "posey_core.h"

using posey::Core;
using posey::LedMode;
using posey::Source;

namespace {

constexpr const char *kT0 = "2026-11-28T00:00:00Z";
constexpr const char *kT1 = "2026-11-28T00:00:01Z";
constexpr const char *kT2 = "2026-11-28T00:00:02Z";

void settle(Core &core, uint32_t start_ms, bool pressed = false) {
    std::array<bool, 4> raw{pressed, false, false, false};
    core.tick(start_ms, raw, kT1);
    core.tick(start_ms + 49, raw, kT1);
    core.tick(start_ms + 50, raw, kT1);
}

void test_press_boot_is_off_and_first_sample_does_not_flip() {
    Core core;
    core.begin(nullptr, false, kT0);
    core.tick(0, {true, false, false, false}, kT1);
    core.tick(49, {true, false, false, false}, kT1);
    TEST_ASSERT_FALSE(core.toggle(0).pressed);
    TEST_ASSERT_FALSE(core.led(0));

    core.tick(50, {true, false, false, false}, kT1);
    TEST_ASSERT_FALSE(core.toggle(0).value);
    TEST_ASSERT_TRUE(core.toggle(0).pressed);
    TEST_ASSERT_TRUE(core.led(0));
    TEST_ASSERT_EQUAL_UINT32(0, core.version());

    // A key held during boot is acknowledged visually but never creates an
    // edge. It must be released and pressed again before a flip is allowed.
    settle(core, 100, false);
    settle(core, 200, true);
    TEST_ASSERT_TRUE(core.toggle(0).value);
    TEST_ASSERT_EQUAL_UINT32(1, core.toggle(0).flips);
}

void test_debounced_press_flips_once_despite_bounce_and_hold() {
    Core core;
    core.begin(nullptr, false, kT0);
    settle(core, 0, false);

    core.tick(100, {true, false, false, false}, kT1);
    core.tick(110, {false, false, false, false}, kT1);
    core.tick(120, {true, false, false, false}, kT1);
    core.tick(169, {true, false, false, false}, kT1);
    TEST_ASSERT_FALSE(core.toggle(0).value);

    core.tick(170, {true, false, false, false}, kT1);
    TEST_ASSERT_TRUE(core.toggle(0).value);
    TEST_ASSERT_EQUAL_UINT32(1, core.toggle(0).flips);
    TEST_ASSERT_EQUAL_UINT32(1, core.version());
    TEST_ASSERT_EQUAL_STRING("key", core.toggle(0).sourceName());
    TEST_ASSERT_TRUE(core.led(0));

    core.tick(500, {true, false, false, false}, kT2);
    TEST_ASSERT_EQUAL_UINT32(1, core.toggle(0).flips);
}

void test_release_does_not_flip_and_press_led_turns_off() {
    Core core;
    core.begin(nullptr, false, kT0);
    settle(core, 0, false);
    settle(core, 100, true);
    settle(core, 200, false);

    TEST_ASSERT_FALSE(core.toggle(0).pressed);
    TEST_ASSERT_FALSE(core.led(0));
    TEST_ASSERT_EQUAL_UINT32(1, core.toggle(0).flips);
}

void test_disabled_input_still_lights_press_led_but_does_not_flip() {
    Core core;
    core.begin(nullptr, false, kT0);
    core.setPinEnabled(0, false, kT0);
    settle(core, 0, false);
    settle(core, 100, true);

    TEST_ASSERT_TRUE(core.toggle(0).pressed);
    TEST_ASSERT_TRUE(core.led(0));
    TEST_ASSERT_FALSE(core.toggle(0).value);
    TEST_ASSERT_EQUAL_UINT32(0, core.version());
}

void test_api_flip_and_value_mode_update_led_and_counters() {
    Core core;
    core.setLedMode(0, LedMode::Value);
    core.begin(nullptr, false, kT0);

    TEST_ASSERT_TRUE(core.flipToggle(0, Source::Api, kT1));
    TEST_ASSERT_TRUE(core.toggle(0).value);
    TEST_ASSERT_TRUE(core.led(0));
    TEST_ASSERT_EQUAL_UINT32(1, core.version());
    TEST_ASSERT_EQUAL_UINT32(1, core.toggle(0).flips);
    TEST_ASSERT_EQUAL_STRING("api", core.toggle(0).sourceName());
    TEST_ASSERT_EQUAL_STRING(kT1, core.toggle(0).since.c_str());

    TEST_ASSERT_TRUE(core.setToggleValue(0, false, Source::Api, kT2));
    TEST_ASSERT_FALSE(core.led(0));
    TEST_ASSERT_EQUAL_UINT32(2, core.version());
}

void test_setting_same_value_does_not_increment_counters() {
    Core core;
    core.begin(nullptr, false, kT0);

    TEST_ASSERT_FALSE(core.setToggleValue(0, false, Source::Api, kT1));
    TEST_ASSERT_EQUAL_UINT32(0, core.version());
    TEST_ASSERT_EQUAL_UINT32(0, core.toggle(0).flips);
    TEST_ASSERT_EQUAL_STRING(kT0, core.toggle(0).since.c_str());
}

void test_noop_enable_preserves_metadata_and_returns_false() {
    Core core;
    core.begin(nullptr, false, kT0);

    TEST_ASSERT_FALSE(core.setPinEnabled(0, true, kT1));
    TEST_ASSERT_EQUAL_STRING(kT0, core.pin(0).since.c_str());
    TEST_ASSERT_TRUE(core.setPinEnabled(0, false, kT1));
    TEST_ASSERT_EQUAL_STRING(kT1, core.pin(0).since.c_str());
}

void test_snapshot_restores_values_flips_version_and_value_led() {
    Core original;
    original.setLedMode(0, LedMode::Value);
    original.begin(nullptr, false, kT0);
    original.flipToggle(0, Source::Api, kT1);
    original.flipToggle(0, Source::Key, kT2);
    original.flipToggle(0, Source::Api, kT2);
    original.setPinEnabled(1, false, kT2);
    const auto saved = original.snapshot();

    Core restored;
    restored.setLedMode(0, LedMode::Value);
    restored.begin(&saved, false, kT2);

    TEST_ASSERT_TRUE(restored.toggle(0).value);
    TEST_ASSERT_TRUE(restored.led(0));
    TEST_ASSERT_EQUAL_UINT32(3, restored.toggle(0).flips);
    TEST_ASSERT_EQUAL_UINT32(3, restored.version());
    TEST_ASSERT_FALSE(restored.pin(1).enabled);
    TEST_ASSERT_EQUAL_STRING("api", restored.toggle(0).sourceName());
}

void test_watchdog_restart_forces_all_indicators_off_without_losing_values() {
    Core original;
    original.setLedMode(0, LedMode::Value);
    original.begin(nullptr, false, kT0);
    original.setToggleValue(0, true, Source::Api, kT1);
    const auto saved = original.snapshot();

    Core restarted;
    restarted.setLedMode(0, LedMode::Value);
    restarted.begin(&saved, true, kT2);

    TEST_ASSERT_TRUE(restarted.toggle(0).value);
    for (size_t i = 0; i < 4; ++i) {
        TEST_ASSERT_FALSE(restarted.led(i));
    }
}

void test_disabling_led_turns_it_off_and_reenable_restores_toggle_feedback() {
    Core core;
    core.setLedMode(0, LedMode::Value);
    core.begin(nullptr, false, kT0);
    core.setToggleValue(0, true, Source::Api, kT1);

    core.setPinEnabled(4, false, kT2);
    TEST_ASSERT_FALSE(core.led(0));
    TEST_ASSERT_FALSE(core.pin(4).enabled);

    core.setPinEnabled(4, true, kT2);
    TEST_ASSERT_TRUE(core.led(0));
    TEST_ASSERT_TRUE(core.toggle(0).value);
}

void test_all_off_does_not_change_toggles_or_indicators() {
    Core core;
    core.setLedMode(0, LedMode::Value);
    core.begin(nullptr, false, kT0);
    core.setToggleValue(0, true, Source::Api, kT1);

    core.allOff();
    TEST_ASSERT_TRUE(core.toggle(0).value);
    TEST_ASSERT_TRUE(core.led(0));
    TEST_ASSERT_EQUAL_UINT32(1, core.version());
}

void test_pin_metadata_uses_named_inputs_and_indicator_outputs() {
    Core core;
    core.begin(nullptr, false, kT0);

    TEST_ASSERT_EQUAL_STRING("key1_sw", core.pin(0).name.c_str());
    TEST_ASSERT_TRUE(core.pin(0).is_input);
    TEST_ASSERT_FALSE(core.pin(0).indicator);
    TEST_ASSERT_EQUAL_STRING("key1_led", core.pin(4).name.c_str());
    TEST_ASSERT_FALSE(core.pin(4).is_input);
    TEST_ASSERT_TRUE(core.pin(4).indicator);
    TEST_ASSERT_EQUAL_STRING("Key 1", core.toggle(0).label.c_str());
}

}  // namespace

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_press_boot_is_off_and_first_sample_does_not_flip);
    RUN_TEST(test_debounced_press_flips_once_despite_bounce_and_hold);
    RUN_TEST(test_release_does_not_flip_and_press_led_turns_off);
    RUN_TEST(test_disabled_input_still_lights_press_led_but_does_not_flip);
    RUN_TEST(test_api_flip_and_value_mode_update_led_and_counters);
    RUN_TEST(test_setting_same_value_does_not_increment_counters);
    RUN_TEST(test_noop_enable_preserves_metadata_and_returns_false);
    RUN_TEST(test_snapshot_restores_values_flips_version_and_value_led);
    RUN_TEST(test_watchdog_restart_forces_all_indicators_off_without_losing_values);
    RUN_TEST(test_disabling_led_turns_it_off_and_reenable_restores_toggle_feedback);
    RUN_TEST(test_all_off_does_not_change_toggles_or_indicators);
    RUN_TEST(test_pin_metadata_uses_named_inputs_and_indicator_outputs);
    return UNITY_END();
}

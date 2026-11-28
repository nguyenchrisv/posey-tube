#include <unity.h>

#include <array>

#include "pin_map.h"

void test_switch_gpio_numbers_match_seeed_header_labels() {
    const std::array<int, 4> expected{0, 1, 2, 21};
    for (size_t i = 0; i < expected.size(); ++i) {
        TEST_ASSERT_EQUAL_INT(expected[i], posey::pins::kSwitchGpios[i]);
    }
}

void test_led_gpio_numbers_match_seeed_header_labels() {
    const std::array<int, 4> expected{19, 20, 18, 22};
    for (size_t i = 0; i < expected.size(); ++i) {
        TEST_ASSERT_EQUAL_INT(expected[i], posey::pins::kLedGpios[i]);
    }
}

void test_all_eight_pins_are_unique_and_avoid_reserved_gpio() {
    const std::array<int, 5> strapping{4, 5, 8, 9, 15};
    const std::array<int, 7> reserved{3, 14, 12, 13, 16, 17, 23};
    std::array<int, 8> used{};
    for (size_t i = 0; i < 4; ++i) {
        used[i] = posey::pins::kSwitchGpios[i];
        used[i + 4] = posey::pins::kLedGpios[i];
    }
    for (size_t i = 0; i < used.size(); ++i) {
        for (size_t j = i + 1; j < used.size(); ++j) {
            TEST_ASSERT_NOT_EQUAL(used[i], used[j]);
        }
        for (int gpio : strapping) {
            TEST_ASSERT_NOT_EQUAL(gpio, used[i]);
        }
        for (int gpio : reserved) {
            TEST_ASSERT_NOT_EQUAL(gpio, used[i]);
        }
    }
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_switch_gpio_numbers_match_seeed_header_labels);
    RUN_TEST(test_led_gpio_numbers_match_seeed_header_labels);
    RUN_TEST(test_all_eight_pins_are_unique_and_avoid_reserved_gpio);
    return UNITY_END();
}

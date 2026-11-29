#include <unity.h>

#include <cstdint>
#include <string>
#include <vector>

#include "state_codec.h"

namespace {

posey::Snapshot sample() {
    posey::Snapshot state;
    state.version = 42;
    state.pin_enabled = {true, false, true, true, false, true, true, true};
    for (size_t i = 0; i < state.toggles.size(); ++i) {
        state.toggles[i].value = i % 2 == 0;
        state.toggles[i].flips = 10 + i;
        state.toggles[i].source = i % 2 == 0 ? posey::Source::Key
                                             : posey::Source::Api;
        state.toggles[i].since = "2026-11-28T00:00:0" + std::to_string(i) + "Z";
    }
    return state;
}

void test_state_round_trip_preserves_persistent_fields() {
    const auto original = sample();
    std::vector<uint8_t> encoded;
    TEST_ASSERT_TRUE(posey::encodeState(original, encoded));
    TEST_ASSERT_TRUE(encoded.size() > 20);

    posey::Snapshot decoded;
    std::string error;
    TEST_ASSERT_TRUE(posey::decodeState(encoded, decoded, error));
    TEST_ASSERT_EQUAL_UINT32(42, decoded.version);
    for (size_t i = 0; i < decoded.toggles.size(); ++i) {
        TEST_ASSERT_EQUAL(original.toggles[i].value, decoded.toggles[i].value);
        TEST_ASSERT_EQUAL_UINT32(original.toggles[i].flips,
                                 decoded.toggles[i].flips);
        TEST_ASSERT_EQUAL_STRING(original.toggles[i].since.c_str(),
                                 decoded.toggles[i].since.c_str());
        TEST_ASSERT_EQUAL_STRING(original.toggles[i].sourceName(),
                                 decoded.toggles[i].sourceName());
    }
    for (size_t i = 0; i < decoded.pin_enabled.size(); ++i) {
        TEST_ASSERT_EQUAL(original.pin_enabled[i], decoded.pin_enabled[i]);
    }
}

void test_crc_detects_single_bit_corruption() {
    auto encoded = std::vector<uint8_t>{};
    TEST_ASSERT_TRUE(posey::encodeState(sample(), encoded));
    encoded[12] ^= 0x01;

    posey::Snapshot decoded;
    std::string error;
    TEST_ASSERT_FALSE(posey::decodeState(encoded, decoded, error));
    TEST_ASSERT_EQUAL_STRING("state checksum mismatch", error.c_str());
}

void test_truncated_and_wrong_magic_storage_is_rejected() {
    auto encoded = std::vector<uint8_t>{};
    TEST_ASSERT_TRUE(posey::encodeState(sample(), encoded));
    encoded.resize(encoded.size() - 1);
    posey::Snapshot decoded;
    std::string error;
    TEST_ASSERT_FALSE(posey::decodeState(encoded, decoded, error));

    TEST_ASSERT_TRUE(posey::encodeState(sample(), encoded));
    encoded[0] = 'X';
    TEST_ASSERT_FALSE(posey::decodeState(encoded, decoded, error));
}

void test_oversized_timestamp_is_not_encoded() {
    auto state = sample();
    state.toggles[0].since.assign(40, 'x');
    std::vector<uint8_t> encoded;
    TEST_ASSERT_FALSE(posey::encodeState(state, encoded));
}

}  // namespace

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_state_round_trip_preserves_persistent_fields);
    RUN_TEST(test_crc_detects_single_bit_corruption);
    RUN_TEST(test_truncated_and_wrong_magic_storage_is_rejected);
    RUN_TEST(test_oversized_timestamp_is_not_encoded);
    return UNITY_END();
}

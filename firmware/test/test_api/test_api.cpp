#include <unity.h>

#include <string>

#include "api.h"

using posey::PinWriteKind;

void test_parse_pin_on_and_enabled() {
    posey::PinWrite write;
    std::string error;
    TEST_ASSERT_TRUE(posey::parsePinWrite("{\"on\":true}", write, error));
    TEST_ASSERT_EQUAL(static_cast<int>(PinWriteKind::On),
                      static_cast<int>(write.kind));
    TEST_ASSERT_TRUE(write.on);

    TEST_ASSERT_TRUE(posey::parsePinWrite("{\"enabled\":false}", write, error));
    TEST_ASSERT_EQUAL(static_cast<int>(PinWriteKind::Enabled),
                      static_cast<int>(write.kind));
    TEST_ASSERT_FALSE(write.enabled);
}

void test_parse_pin_pulse_bounds_and_type() {
    posey::PinWrite write;
    std::string error;
    TEST_ASSERT_TRUE(posey::parsePinWrite("{\"pulse_ms\":10000}", write, error));
    TEST_ASSERT_EQUAL(static_cast<int>(PinWriteKind::Pulse),
                      static_cast<int>(write.kind));
    TEST_ASSERT_EQUAL_INT32(10000, write.pulse_ms);

    TEST_ASSERT_FALSE(posey::parsePinWrite("{\"pulse_ms\":0}", write, error));
    TEST_ASSERT_EQUAL_STRING("'pulse_ms' must be 1..10000", error.c_str());
    TEST_ASSERT_FALSE(posey::parsePinWrite("{\"pulse_ms\":10001}", write, error));
    TEST_ASSERT_FALSE(posey::parsePinWrite("{\"pulse_ms\":true}", write, error));
    TEST_ASSERT_EQUAL_STRING("'pulse_ms' must be an integer", error.c_str());
}

void test_parse_pin_rejects_ambiguous_missing_and_malformed_bodies() {
    posey::PinWrite write;
    std::string error;
    TEST_ASSERT_FALSE(posey::parsePinWrite("{\"on\":true,\"pulse_ms\":5}", write, error));
    TEST_ASSERT_EQUAL_STRING("provide 'on' or 'pulse_ms', not both", error.c_str());
    TEST_ASSERT_FALSE(posey::parsePinWrite("{\"on\":true,\"enabled\":true}", write, error));
    TEST_ASSERT_EQUAL_STRING("'enabled' must be sent alone", error.c_str());
    TEST_ASSERT_FALSE(posey::parsePinWrite("{}", write, error));
    TEST_ASSERT_FALSE(posey::parsePinWrite("not json", write, error));
    TEST_ASSERT_EQUAL_STRING("invalid JSON body", error.c_str());
    TEST_ASSERT_FALSE(posey::parsePinWrite("[]", write, error));
    TEST_ASSERT_EQUAL_STRING("body must be a JSON object", error.c_str());
}

void test_parse_pin_rejects_wrong_types_duplicates_and_trailing_data() {
    posey::PinWrite write;
    std::string error;
    TEST_ASSERT_FALSE(posey::parsePinWrite("{\"on\":\"true\"}", write, error));
    TEST_ASSERT_EQUAL_STRING("'on' must be a boolean", error.c_str());
    TEST_ASSERT_FALSE(posey::parsePinWrite("{\"enabled\":1}", write, error));
    TEST_ASSERT_EQUAL_STRING("'enabled' must be a boolean", error.c_str());
    TEST_ASSERT_FALSE(posey::parsePinWrite("{\"on\":true,\"on\":false}", write, error));
    TEST_ASSERT_FALSE(posey::parsePinWrite("{\"on\":true} trailing", write, error));
}

void test_parser_allows_unknown_scalar_metadata_like_pi_service() {
    posey::PinWrite write;
    std::string error;
    TEST_ASSERT_TRUE(posey::parsePinWrite(
        " {\"note\":\"bench test\",\"on\":false,\"nullable\":null} ", write, error));
    TEST_ASSERT_FALSE(write.on);
}

void test_parse_toggle_value_and_flip() {
    posey::ToggleWrite write;
    std::string error;
    TEST_ASSERT_TRUE(posey::parseToggleWrite("{\"value\":true}", write, error));
    TEST_ASSERT_TRUE(write.has_value);
    TEST_ASSERT_TRUE(write.value);
    TEST_ASSERT_FALSE(write.flip);

    TEST_ASSERT_TRUE(posey::parseToggleWrite("{\"flip\":true}", write, error));
    TEST_ASSERT_FALSE(write.has_value);
    TEST_ASSERT_TRUE(write.flip);
}

void test_parse_toggle_requires_exactly_one_valid_operation() {
    posey::ToggleWrite write;
    std::string error;
    TEST_ASSERT_FALSE(posey::parseToggleWrite("{}", write, error));
    TEST_ASSERT_FALSE(posey::parseToggleWrite("{\"value\":true,\"flip\":true}", write, error));
    TEST_ASSERT_FALSE(posey::parseToggleWrite("{\"flip\":false}", write, error));
    TEST_ASSERT_FALSE(posey::parseToggleWrite("{\"value\":1}", write, error));
}

void test_constant_time_compare_handles_content_and_length() {
    TEST_ASSERT_TRUE(posey::constantTimeEquals("abc123", "abc123"));
    TEST_ASSERT_FALSE(posey::constantTimeEquals("abc123", "abc124"));
    TEST_ASSERT_FALSE(posey::constantTimeEquals("abc123", "abc12"));
    TEST_ASSERT_FALSE(posey::constantTimeEquals("", "x"));
    TEST_ASSERT_TRUE(posey::constantTimeEquals("", ""));
}

void test_bearer_auth_matches_pi_shape_without_leaking_token() {
    const std::string token = "test-token-not-a-real-secret";
    TEST_ASSERT_TRUE(posey::isAuthorized("Bearer " + token, token));
    TEST_ASSERT_TRUE(posey::isAuthorized("Bearer " + token + "  ", token));
    TEST_ASSERT_FALSE(posey::isAuthorized("", token));
    TEST_ASSERT_FALSE(posey::isAuthorized("bearer " + token, token));
    TEST_ASSERT_FALSE(posey::isAuthorized("Bearer wrong", token));
    TEST_ASSERT_FALSE(posey::isAuthorized("Bearer ", token));
    TEST_ASSERT_FALSE(posey::isAuthorized("Bearer " + token, ""));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_parse_pin_on_and_enabled);
    RUN_TEST(test_parse_pin_pulse_bounds_and_type);
    RUN_TEST(test_parse_pin_rejects_ambiguous_missing_and_malformed_bodies);
    RUN_TEST(test_parse_pin_rejects_wrong_types_duplicates_and_trailing_data);
    RUN_TEST(test_parser_allows_unknown_scalar_metadata_like_pi_service);
    RUN_TEST(test_parse_toggle_value_and_flip);
    RUN_TEST(test_parse_toggle_requires_exactly_one_valid_operation);
    RUN_TEST(test_constant_time_compare_handles_content_and_length);
    RUN_TEST(test_bearer_auth_matches_pi_shape_without_leaking_token);
    return UNITY_END();
}

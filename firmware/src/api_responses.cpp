#include "api_responses.h"

String jsonQuote(const String &value) {
    String result = "\"";
    for (size_t i = 0; i < value.length(); ++i) {
        const unsigned char c = value[i];
        switch (c) {
            case '"': result += "\\\""; break;
            case '\\': result += "\\\\"; break;
            case '\b': result += "\\b"; break;
            case '\f': result += "\\f"; break;
            case '\n': result += "\\n"; break;
            case '\r': result += "\\r"; break;
            case '\t': result += "\\t"; break;
            default:
                if (c < 0x20) {
                    char escaped[7];
                    snprintf(escaped, sizeof(escaped), "\\u%04x", c);
                    result += escaped;
                } else {
                    result += static_cast<char>(c);
                }
        }
    }
    result += '"';
    return result;
}

static String jsonBool(bool value) {
    return value ? "true" : "false";
}

String pinJson(const posey::PinState &pin) {
    String result = "{\"name\":";
    result += jsonQuote(pin.name.c_str());
    result += ",\"label\":";
    result += jsonQuote(pin.label.c_str());
    result += ",\"direction\":";
    result += jsonQuote(pin.is_input ? "in" : "out");
    result += ",\"on\":";
    result += jsonBool(pin.on);
    result += ",\"enabled\":";
    result += jsonBool(pin.enabled);
    result += ",\"since\":";
    result += jsonQuote(pin.since.c_str());
    result += '}';
    return result;
}

String toggleJson(const posey::ToggleState &toggle) {
    String result = "{\"name\":";
    result += jsonQuote(toggle.name.c_str());
    result += ",\"label\":";
    result += jsonQuote(toggle.label.c_str());
    result += ",\"value\":";
    result += jsonBool(toggle.value);
    result += ",\"since\":";
    result += jsonQuote(toggle.since.c_str());
    result += ",\"flips\":";
    result += String(toggle.flips);
    result += ",\"source\":";
    result += jsonQuote(toggle.sourceName());
    result += ",\"pressed\":";
    result += jsonBool(toggle.pressed);
    result += '}';
    return result;
}

String errorJson(const String &message) {
    return "{\"error\":" + jsonQuote(message) + '}';
}

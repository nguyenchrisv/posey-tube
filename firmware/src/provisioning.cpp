#include "provisioning.h"

namespace {

int hexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool decodeHex(const String &hex, String &decoded) {
    if ((hex.length() % 2) != 0 || hex.length() > 256) return false;
    decoded = "";
    decoded.reserve(hex.length() / 2);
    for (size_t i = 0; i < hex.length(); i += 2) {
        const int high = hexDigit(hex[i]);
        const int low = hexDigit(hex[i + 1]);
        if (high < 0 || low < 0) return false;
        const char value = static_cast<char>((high << 4) | low);
        if (value == '\0') return false;
        decoded += value;
    }
    return true;
}

bool printable(const String &value, bool allow_space) {
    for (char c : value) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 32 || u > 126 || (!allow_space && u == ' ')) return false;
    }
    return true;
}

}  // namespace

bool Provisioning::begin() {
    if (!preferences_.begin("posey-prov", false)) {
        Serial.println("ERROR: provisioning storage unavailable");
        config_.valid = false;
        return false;
    }
    if (preferences_.getBool("ready", false)) {
        config_.ssid = preferences_.getString("ssid", "");
        config_.wifi_password = preferences_.getString("wifi_pass", "");
        config_.api_token = preferences_.getString("api_token", "");
        config_.ota_password = preferences_.getString("ota_pass", "");
        config_.valid = validate(config_);
    }
    if (!config_.valid) {
        Serial.println("PROVISIONING REQUIRED: run scripts/provision.py over USB");
    }
    return config_.valid;
}

bool Provisioning::validate(const ProvisionConfig &config) const {
    return config.ssid.length() >= 1 && config.ssid.length() <= 32 &&
           config.wifi_password.length() >= 8 &&
           config.wifi_password.length() <= 63 &&
           printable(config.wifi_password, true) &&
           config.api_token.length() >= 32 && config.api_token.length() <= 128 &&
           printable(config.api_token, false) &&
           config.ota_password.length() >= 16 && config.ota_password.length() <= 64 &&
           printable(config.ota_password, false);
}

bool Provisioning::setHexValue(const String &key, const String &hex) {
    String value;
    if (!decodeHex(hex, value)) {
        Serial.println("ERR INVALID_HEX");
        return false;
    }
    if (key == "WIFI_SSID") pending_.ssid = value;
    else if (key == "WIFI_PASSWORD") pending_.wifi_password = value;
    else if (key == "API_TOKEN") pending_.api_token = value;
    else if (key == "OTA_PASSWORD") pending_.ota_password = value;
    else {
        Serial.println("ERR UNKNOWN_KEY");
        return false;
    }
    Serial.println("OK");
    return true;
}

void Provisioning::dispatch(String line) {
    line.trim();
    if (line == "POSEY_PROVISION_V1") {
        pending_ = ProvisionConfig{};
        session_ = true;
        Serial.println("READY");
        return;
    }
    if (line == "STATUS") {
        Serial.println(config_.valid ? "STATUS PROVISIONED" : "STATUS UNPROVISIONED");
        return;
    }
    if (!session_) {
        Serial.println("ERR EXPECTED_HELLO");
        return;
    }
    if (line == "CANCEL") {
        pending_ = ProvisionConfig{};
        session_ = false;
        Serial.println("CANCELLED");
        return;
    }
    if (line.startsWith("SET ")) {
        const int key_end = line.indexOf(' ', 4);
        if (key_end < 0) {
            Serial.println("ERR SET_KEY_HEX");
            return;
        }
        setHexValue(line.substring(4, key_end), line.substring(key_end + 1));
        return;
    }
    if (line == "COMMIT") {
        if (!validate(pending_)) {
            Serial.println("ERR INVALID_OR_INCOMPLETE_CONFIG");
            return;
        }
        preferences_.putBool("ready", false);
        const bool written = preferences_.putString("ssid", pending_.ssid) > 0 &&
                             preferences_.putString("wifi_pass", pending_.wifi_password) > 0 &&
                             preferences_.putString("api_token", pending_.api_token) > 0 &&
                             preferences_.putString("ota_pass", pending_.ota_password) > 0 &&
                             preferences_.putBool("ready", true);
        if (!written) {
            preferences_.putBool("ready", false);
            Serial.println("ERR STORAGE_WRITE");
            return;
        }
        config_ = pending_;
        config_.valid = true;
        pending_ = ProvisionConfig{};
        session_ = false;
        restart_requested_ = true;
        Serial.println("COMMITTED");
        return;
    }
    Serial.println("ERR UNKNOWN_COMMAND");
}

void Provisioning::handleSerial() {
    while (Serial.available() > 0) {
        const char c = static_cast<char>(Serial.read());
        if (c == '\r') continue;
        if (c == '\n') {
            if (!overflow_ && input_.length() > 0) dispatch(input_);
            if (overflow_) Serial.println("ERR LINE_TOO_LONG");
            input_ = "";
            overflow_ = false;
            continue;
        }
        if (input_.length() >= 300) {
            overflow_ = true;
            input_ = "";
            continue;
        }
        if (!overflow_) input_ += c;
    }
}

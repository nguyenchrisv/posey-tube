#pragma once

#include <Arduino.h>
#include <Preferences.h>

struct ProvisionConfig {
    String ssid;
    String wifi_password;
    String api_token;
    String ota_password;
    bool valid{false};
};

class Provisioning {
public:
    bool begin();
    void handleSerial();
    const ProvisionConfig &config() const { return config_; }
    bool restartRequested() const { return restart_requested_; }

private:
    void dispatch(String line);
    bool setHexValue(const String &command, const String &hex);
    bool validate(const ProvisionConfig &config) const;

    Preferences preferences_;
    ProvisionConfig config_;
    ProvisionConfig pending_;
    String input_;
    bool session_{false};
    bool overflow_{false};
    bool restart_requested_{false};
};

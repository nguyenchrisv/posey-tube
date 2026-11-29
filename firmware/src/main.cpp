#include <Arduino.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include <esp_system.h>

#include "api_server.h"
#include "app_config.h"
#include "pin_map.h"
#include "posey_core.h"
#include "provisioning.h"
#include "storage.h"
#include "time_util.h"

namespace {

posey::Core core;
Storage storage;
Provisioning provisioning;
ApiServer apiServer;
bool network_started = false;
bool mdns_started = false;
uint32_t last_sample = 0;
uint32_t last_reconnect = 0;

bool watchdogReset() {
    switch (esp_reset_reason()) {
        case ESP_RST_INT_WDT:
        case ESP_RST_TASK_WDT:
        case ESP_RST_WDT:
        case ESP_RST_PANIC:
            return true;
        default:
            return false;
    }
}

void initializePins() {
    // Set every LED low immediately after reset, before NVS, Wi-Fi or HTTP.
    for (int gpio : posey::pins::kLedGpios) {
        digitalWrite(gpio, LOW);
        pinMode(gpio, OUTPUT);
    }
    for (int gpio : posey::pins::kSwitchGpios) {
        pinMode(gpio, INPUT_PULLUP);
    }
}

void applyLeds() {
    for (size_t i = 0; i < posey::kToggleCount; ++i) {
        digitalWrite(posey::pins::kLedGpios[i], core.led(i) ? HIGH : LOW);
    }
}

void startNetwork() {
    if (network_started || !provisioning.config().valid) return;
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    WiFi.setAutoReconnect(true);
    WiFi.setHostname("posey-tube");
    WiFi.begin(provisioning.config().ssid.c_str(),
               provisioning.config().wifi_password.c_str());
    configTime(0, 0, "pool.ntp.org", "time.nist.gov");
    apiServer.begin(core, storage, provisioning.config());
    network_started = true;
    Serial.println("HTTP 8090 enabled; waiting for Wi-Fi (secrets are not logged)");
}

void maintainNetwork(uint32_t now) {
    if (!network_started) return;
    if (WiFi.status() == WL_CONNECTED) {
        if (!mdns_started) {
            mdns_started = MDNS.begin("posey-tube");
            if (mdns_started) {
                MDNS.addService("http", "tcp", 8090);
                Serial.println("mDNS: posey-tube.local; HTTP 8090");
            }
        }
        return;
    }
    if (mdns_started) {
        MDNS.end();
        mdns_started = false;
    }
    if (now - last_reconnect >= 30000) {
        last_reconnect = now;
        WiFi.reconnect();
    }
}

}  // namespace

void setup() {
    initializePins();
    Serial.begin(115200);

    const bool storage_ready = storage.begin();
    provisioning.begin();
    posey::Snapshot saved;
    const bool has_saved = storage_ready && storage.load(saved);
    const std::string now(isoNow().c_str());
    for (size_t i = 0; i < posey::kToggleCount; ++i) {
        core.setLedMode(i, posey::config::kLedMode);
    }
    core.begin(has_saved ? &saved : nullptr, watchdogReset(), now);
    applyLeds();
    startNetwork();
    Serial.println("posey-tube XIAO ESP32-C6 ready");
}

void loop() {
    const uint32_t now = millis();
    provisioning.handleSerial();
    if (provisioning.restartRequested()) {
        delay(250);
        ESP.restart();
    }
    maintainNetwork(now);

    if (now - last_sample >= 5) {
        last_sample = now;
        std::array<bool, posey::kToggleCount> raw{};
        for (size_t i = 0; i < raw.size(); ++i) {
            raw[i] = digitalRead(posey::pins::kSwitchGpios[i]) == LOW;
        }
        const uint32_t old_version = core.version();
        const std::string since(isoNow().c_str());
        core.tick(now, raw, since);
        applyLeds();
        if (core.version() != old_version) storage.save(core);
    }

    if (network_started) apiServer.handle();
    delay(2);
}

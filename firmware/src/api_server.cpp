#include "api_server.h"

#include <WiFi.h>
#include <uri/UriBraces.h>

#include "api.h"
#include "api_responses.h"
#include "time_util.h"

void ApiServer::begin(posey::Core &core, Storage &storage,
                      const ProvisionConfig &config) {
    core_ = &core;
    storage_ = &storage;
    api_token_ = config.api_token;

    server_.on("/health", HTTP_GET, [this]() { health(); });
    server_.on("/pins", HTTP_GET, [this]() {
        if (requireAuth()) listPins();
    });
    server_.on(UriBraces("/pins/{}"), HTTP_GET, [this]() {
        if (!requireAuth()) return;
        const int index = findPin(server_.pathArg(0));
        if (index < 0) sendError(404, "unknown pin");
        else sendPin(index);
    });
    server_.on(UriBraces("/pins/{}"), HTTP_POST, [this]() { writePin(); });
    server_.on("/toggles", HTTP_GET, [this]() {
        if (!requireAuth()) listToggles();
    });
    server_.on(UriBraces("/toggles/{}"), HTTP_GET, [this]() {
        if (!requireAuth()) return;
        const int index = findToggle(server_.pathArg(0));
        if (index < 0) sendError(404, "unknown toggle");
        else sendToggle(index);
    });
    server_.on(UriBraces("/toggles/{}"), HTTP_POST, [this]() { writeToggle(); });
    server_.on("/all-off", HTTP_POST, [this]() { allOff(); });
    updater_.setup(&server_, "/update", "admin", config.ota_password);
    server_.onNotFound([this]() { notFound(); });

    static const char *headers[] = {"Authorization", "Origin", "Host"};
    server_.collectHeaders(headers, 3);
    server_.begin();
}

void ApiServer::handle() {
    server_.handleClient();
}

bool ApiServer::requireAuth() {
    const std::string authorization(server_.header("Authorization").c_str());
    const std::string token(api_token_.c_str());
    if (posey::isAuthorized(authorization, token)) return true;
    sendError(401, "invalid token");
    return false;
}

bool ApiServer::bodyAllowed() {
    // Application-level bound only: WebServer has already buffered the body.
    // The service is trusted-LAN-only, not exposed to untrusted Internet DoS.
    if (server_.arg("plain").length() <= 2048) return true;
    sendError(413, "request body too large");
    return false;
}

void ApiServer::sendError(int code, const String &message) {
    server_.send(code, "application/json", errorJson(message));
}

int ApiServer::findPin(const String &name) {
    for (size_t i = 0; i < posey::kPinCount; ++i) {
        if (name == core_->pin(i).name.c_str()) return static_cast<int>(i);
    }
    return -1;
}

int ApiServer::findToggle(const String &name) {
    for (size_t i = 0; i < posey::kToggleCount; ++i) {
        if (name == core_->toggle(i).name.c_str()) return static_cast<int>(i);
    }
    return -1;
}

void ApiServer::sendPin(int index) {
    server_.send(200, "application/json", pinJson(core_->pin(index)));
}

void ApiServer::sendToggle(int index) {
    server_.send(200, "application/json", toggleJson(core_->toggle(index)));
}

void ApiServer::listPins() {
    String response = "{\"pins\":[";
    for (size_t i = 0; i < posey::kPinCount; ++i) {
        if (i > 0) response += ',';
        response += pinJson(core_->pin(i));
    }
    response += "]}";
    server_.send(200, "application/json", response);
}

void ApiServer::listToggles() {
    String response = "{\"toggles\":[";
    for (size_t i = 0; i < posey::kToggleCount; ++i) {
        if (i > 0) response += ',';
        response += toggleJson(core_->toggle(i));
    }
    response += "],\"version\":";
    response += String(core_->version());
    response += '}';
    server_.send(200, "application/json", response);
}

void ApiServer::health() {
    const bool persistence_ok = storage_->ready();
    String response = "{\"ok\":";
    response += persistence_ok ? "true" : "false";
    response += ",\"version\":";
    response += jsonQuote(POSEY_FIRMWARE_VERSION);
    response += ",\"status\":";
    response += jsonQuote(persistence_ok ? "ok" : "degraded");
    response += ",\"service\":\"posey-tube-esp32c6\",\"firmware_version\":";
    response += jsonQuote(POSEY_FIRMWARE_VERSION);
    response += ",\"uptime_s\":";
    response += String(millis() / 1000);
    response += ",\"ip\":";
    response += jsonQuote(WiFi.status() == WL_CONNECTED
                              ? WiFi.localIP().toString() : "0.0.0.0");
    response += ",\"persistence_ok\":";
    response += persistence_ok ? "true" : "false";
    response += '}';
    server_.send(persistence_ok ? 200 : 503, "application/json", response);
}

void ApiServer::writePin() {
    if (!requireAuth() || !bodyAllowed()) return;
    const std::string body(server_.arg("plain").c_str());
    posey::PinWrite write;
    std::string error;
    if (!posey::parsePinWrite(body, write, error)) {
        sendError(422, error.c_str());
        return;
    }
    const int index = findPin(server_.pathArg(0));
    if (index < 0) {
        sendError(404, "unknown pin");
        return;
    }
    const auto pin = core_->pin(index);
    if (write.kind == posey::PinWriteKind::Enabled) {
        if (pin.enabled != write.enabled && !storage_->ready()) {
            sendError(503, "persistent storage unavailable; enable state unchanged");
            return;
        }
        const bool changed = core_->setPinEnabled(
            index, write.enabled, std::string(isoNow().c_str()));
        if (changed && !storage_->save(*core_)) {
            sendError(503, "enable change is volatile: persistent write failed");
            return;
        }
        sendPin(index);
        return;
    }
    if (pin.is_input) {
        sendError(409, "pin is an input");
        return;
    }
    if (pin.indicator) {
        sendError(409, "indicator outputs are driven by their toggle");
        return;
    }
    // The four-key XIAO build has no generic load outputs. Keeping direct
    // writes rejected prevents a future pin from bypassing max_on_s/all-off.
    sendError(409, "no directly writable load output on this pin");
}

void ApiServer::writeToggle() {
    if (!requireAuth() || !bodyAllowed()) return;
    const std::string body(server_.arg("plain").c_str());
    posey::ToggleWrite write;
    std::string error;
    if (!posey::parseToggleWrite(body, write, error)) {
        sendError(422, error.c_str());
        return;
    }
    const int index = findToggle(server_.pathArg(0));
    if (index < 0) {
        sendError(404, "unknown toggle");
        return;
    }
    const bool will_change = write.flip || core_->toggle(index).value != write.value;
    if (will_change && !storage_->ready()) {
        sendError(503, "persistent storage unavailable; toggle unchanged");
        return;
    }
    const std::string since(isoNow().c_str());
    const bool changed = write.flip
                             ? core_->flipToggle(index, posey::Source::Api, since)
                             : core_->setToggleValue(index, write.value,
                                                     posey::Source::Api, since);
    if (changed && !storage_->save(*core_)) {
        sendError(503, "toggle change is volatile: persistent write failed");
        return;
    }
    sendToggle(index);
}

void ApiServer::allOff() {
    if (!requireAuth()) return;
    core_->allOff();
    server_.send(200, "application/json", "{\"ok\":true}");
}

void ApiServer::notFound() {
    if (server_.uri() == "/health") {
        sendError(405, "method not allowed");
        return;
    }
    if (!requireAuth()) return;
    if (server_.uri() == "/pins" || server_.uri() == "/toggles" ||
        server_.uri() == "/all-off") {
        sendError(405, "method not allowed");
        return;
    }
    sendError(404, "not found");
}

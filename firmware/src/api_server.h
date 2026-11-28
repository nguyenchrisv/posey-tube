#pragma once

#include <Arduino.h>
#include <HTTPUpdateServer.h>
#include <WebServer.h>

#include "posey_core.h"
#include "provisioning.h"
#include "storage.h"

class ApiServer {
public:
    void begin(posey::Core &core, Storage &storage,
               const ProvisionConfig &config);
    void handle();

private:
    bool requireAuth();
    bool bodyAllowed();
    void sendError(int code, const String &message);
    int findPin(const String &name);
    int findToggle(const String &name);
    void sendPin(int index);
    void sendToggle(int index);
    void listPins();
    void listToggles();
    void health();
    void writePin();
    void writeToggle();
    void allOff();
    void notFound();

    posey::Core *core_{nullptr};
    Storage *storage_{nullptr};
    String api_token_;
    WebServer server_{8090};
    HTTPUpdateServer updater_;
};

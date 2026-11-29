#include "storage.h"

#include <Arduino.h>

#include <vector>

#include "state_codec.h"

bool Storage::begin() {
    ready_ = preferences_.begin("posey-state", false);
    if (!ready_) {
        Serial.println("ERROR: persistent state storage unavailable");
    }
    return ready_;
}

bool Storage::load(posey::Snapshot &snapshot) {
    if (!ready_) {
        return false;
    }
    const size_t length = preferences_.getBytesLength("state");
    if (length == 0 || length > 256) {
        return false;
    }
    std::vector<uint8_t> encoded(length);
    if (preferences_.getBytes("state", encoded.data(), length) != length) {
        Serial.println("WARNING: stored state could not be read; defaults restored");
        return false;
    }
    std::string error;
    if (!posey::decodeState(encoded, snapshot, error)) {
        Serial.println("WARNING: invalid stored state discarded; defaults restored");
        return false;
    }
    return true;
}

bool Storage::save(const posey::Core &core) {
    if (!ready_) {
        return false;
    }
    std::vector<uint8_t> encoded;
    if (!posey::encodeState(core.snapshot(), encoded)) {
        return false;
    }
    const bool saved = preferences_.putBytes("state", encoded.data(), encoded.size()) ==
                       encoded.size();
    if (!saved) {
        // Health becomes degraded and later durable mutations are rejected.
        // A reboot may retry NVS initialization; never report a volatile
        // change as durably saved.
        ready_ = false;
        Serial.println("ERROR: persistent state write failed");
    }
    return saved;
}

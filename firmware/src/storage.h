#pragma once

#include <Preferences.h>

#include "posey_core.h"

class Storage {
public:
    bool begin();
    bool load(posey::Snapshot &snapshot);
    bool save(const posey::Core &core);
    bool ready() const { return ready_; }

private:
    Preferences preferences_;
    bool ready_{false};
};

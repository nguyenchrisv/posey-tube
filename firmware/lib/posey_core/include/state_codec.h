#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "posey_core.h"

namespace posey {

bool encodeState(const Snapshot &state, std::vector<uint8_t> &encoded);
bool decodeState(const std::vector<uint8_t> &encoded, Snapshot &state,
                 std::string &error);

}  // namespace posey

#pragma once

#include <cstdint>
#include <string>

namespace posey {

enum class PinWriteKind { On, Pulse, Enabled };

struct PinWrite {
    PinWriteKind kind{PinWriteKind::On};
    bool on{false};
    bool enabled{false};
    int32_t pulse_ms{0};
};

struct ToggleWrite {
    bool has_value{false};
    bool value{false};
    bool flip{false};
};

bool parsePinWrite(const std::string &body, PinWrite &write,
                   std::string &error);
bool parseToggleWrite(const std::string &body, ToggleWrite &write,
                      std::string &error);
bool constantTimeEquals(const std::string &left, const std::string &right);
bool isAuthorized(const std::string &authorization,
                  const std::string &token);

}  // namespace posey

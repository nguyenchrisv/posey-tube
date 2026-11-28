#include "time_util.h"

#include <ctime>

bool clockIsSet() {
    return time(nullptr) >= 1700000000;
}

String isoNow() {
    if (!clockIsSet()) {
        return "";
    }
    time_t now = time(nullptr);
    struct tm utc {};
    gmtime_r(&now, &utc);
    char buffer[25];
    strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &utc);
    return String(buffer);
}

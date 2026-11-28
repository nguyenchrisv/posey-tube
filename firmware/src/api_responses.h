#pragma once

#include <Arduino.h>

#include "posey_core.h"

String jsonQuote(const String &value);
String pinJson(const posey::PinState &pin);
String toggleJson(const posey::ToggleState &toggle);
String errorJson(const String &message);

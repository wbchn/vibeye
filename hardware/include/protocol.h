#pragma once
#include <Arduino.h>
#include "device_state.h"

enum class ParseResult : uint8_t { APPLIED, IGNORED, INVALID, INCOMPATIBLE };

ParseResult applySnapshot(DeviceState &state, const uint8_t *payload, size_t length);
ParseResult applyEvent(DeviceState &state, const uint8_t *payload, size_t length, uint32_t now);
ParseResult applyHeartbeat(DeviceState &state, const uint8_t *payload, size_t length, uint32_t now);
ParseResult applyAvailability(DeviceState &state, const uint8_t *payload, size_t length);
String utf8Truncate(const String &text, size_t codepoints);

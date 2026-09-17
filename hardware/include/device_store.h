#pragma once
#include <Arduino.h>

class DeviceStore {
 public:
  bool begin();
  bool load(String &payload);
  bool save(const uint8_t *payload, size_t length);
};

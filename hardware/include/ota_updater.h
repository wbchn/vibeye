#pragma once
#include <Arduino.h>
#include "device_state.h"

class OtaUpdater {
 public:
  void begin(const DeviceConfig &config) { config_ = &config; }
  void loop(uint32_t now, bool networkReady);

 private:
  bool check();
  bool install(const String &url, const String &expectedSha256, size_t size);
  const DeviceConfig *config_ = nullptr;
  uint32_t nextCheckMs_ = 60000;
};

#pragma once
#include <Arduino.h>
#include "device_state.h"

class NetworkManager {
 public:
  void begin(const DeviceConfig &config);
  void loop(uint32_t now);
  void connectNow(uint32_t now);
  bool connected() const;
  uint32_t retryInMs(uint32_t now) const;

 private:
  const DeviceConfig *config_ = nullptr;
  uint32_t nextAttemptMs_ = 0;
  uint32_t attemptStartedMs_ = 0;
  uint32_t backoffMs_ = 1000;
  bool connecting_ = false;
};

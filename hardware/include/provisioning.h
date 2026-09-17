#pragma once
#include <DNSServer.h>
#include <Preferences.h>
#include <WebServer.h>
#include "device_state.h"

class Provisioning {
 public:
  bool begin(DeviceConfig &config);
  void loop();
  void clear();
  bool active() const { return portalActive_; }

 private:
  void startPortal();
  void showForm();
  void saveForm();
  Preferences preferences_;
  DNSServer dns_;
  WebServer web_{80};
  DeviceConfig *config_ = nullptr;
  bool portalActive_ = false;
};

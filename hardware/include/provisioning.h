#pragma once
#include <DNSServer.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include "device_state.h"

class Provisioning {
 public:
  bool begin(DeviceConfig &config);
  bool startPortal();
  bool saveBrightness(uint8_t value);
  void loop();
  void clear();
  bool active() const { return portalActive_; }
  const String &apName() const { return apName_; }
  String apIp() const { return WiFi.softAPIP().toString(); }

 private:
  void showForm();
  void saveForm();
  Preferences preferences_;
  DNSServer dns_;
  WebServer web_{80};
  DeviceConfig *config_ = nullptr;
  bool portalActive_ = false;
  bool routesConfigured_ = false;
  String apName_;
};

#pragma once
#include <PubSubClient.h>
#include <WiFiClient.h>
#include <WiFiClientSecure.h>
#include "device_state.h"
#include "device_store.h"

class MqttTransport {
 public:
  MqttTransport(DeviceState &state, DeviceStore &store);
  void begin(const DeviceConfig &config);
  void loop(uint32_t now, bool networkReady, ViewMode mode);
  void stop();
  bool connected() { return mqtt_.connected(); }

 private:
  void connect(uint32_t now);
  void message(char *topic, uint8_t *payload, unsigned int length);
  void telemetry(uint32_t now, ViewMode mode);
  String hostTopic(const char *leaf) const;
  String deviceTopic(const char *leaf) const;
  DeviceState &state_;
  DeviceStore &store_;
  const DeviceConfig *config_ = nullptr;
  WiFiClient plain_;
  WiFiClientSecure secure_;
  PubSubClient mqtt_{plain_};
  uint32_t nextAttemptMs_ = 0;
  uint32_t backoffMs_ = 1000;
  uint32_t lastTelemetryMs_ = 0;
};

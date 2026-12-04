#include <ArduinoJson.h>
#include <WiFi.h>
#include "config.h"
#include "mqtt_transport.h"
#include "protocol.h"

MqttTransport::MqttTransport(DeviceState &state, DeviceStore &store) : state_(state), store_(store) {}

String MqttTransport::hostTopic(const char *leaf) const { return "vibeye/v2/hosts/" + config_->hostId + "/" + leaf; }
String MqttTransport::deviceTopic(const char *leaf) const { return "vibeye/v2/devices/" + config_->deviceId + "/" + leaf; }

void MqttTransport::begin(const DeviceConfig &config) {
  config_ = &config;
  if (config.tls) {
    const char *ca = VIBEYE_MQTT_CA_CERT;
    if (strlen(ca)) secure_.setCACert(ca);
    mqtt_.setClient(secure_);
  } else mqtt_.setClient(plain_);
  mqtt_.setServer(config.brokerHost.c_str(), config.brokerPort);
  mqtt_.setBufferSize(VIBEYE_MQTT_BUFFER);
  mqtt_.setSocketTimeout(3);
  mqtt_.setCallback([this](char *topic, uint8_t *payload, unsigned int length) { message(topic, payload, length); });
}

void MqttTransport::connect(uint32_t now) {
  if (!config_ || now < nextAttemptMs_) return;
  if (config_->tls && strlen(VIBEYE_MQTT_CA_CERT) == 0) {
    if (state_.hostStatus != "TLS CA missing") {
      state_.hostStatus = "TLS CA missing";
      state_.dirty = true;
    }
    nextAttemptMs_ = now + 60000;
    return;
  }
  StaticJsonDocument<192> offline;
  offline["schema"] = 2; offline["device_id"] = config_->deviceId; offline["status"] = "offline";
  String will; serializeJson(offline, will);
  bool ok = mqtt_.connect(
    ("vibeye-device-" + config_->deviceId).c_str(), config_->mqttUsername.c_str(), config_->mqttPassword.c_str(),
    deviceTopic("availability").c_str(), 1, true, will.c_str());
  if (!ok) {
    nextAttemptMs_ = now + backoffMs_; backoffMs_ = min<uint32_t>(backoffMs_ * 2, 8000); return;
  }
  backoffMs_ = 1000;
  mqtt_.subscribe(hostTopic("availability").c_str(), 1);
  mqtt_.subscribe(hostTopic("heartbeat").c_str(), 0);
  mqtt_.subscribe(hostTopic("snapshot").c_str(), 1);
  mqtt_.subscribe(hostTopic("event").c_str(), 1);
  StaticJsonDocument<192> online;
  online["schema"] = 2; online["device_id"] = config_->deviceId; online["status"] = "online";
  String payload; serializeJson(online, payload);
  mqtt_.publish(deviceTopic("availability").c_str(), payload.c_str(), true);
}

void MqttTransport::message(char *topic, uint8_t *payload, unsigned int length) {
  String value(topic);
  ParseResult result = ParseResult::IGNORED;
  if (value == hostTopic("snapshot")) {
    result = applySnapshot(state_, payload, length);
    if (result == ParseResult::APPLIED) store_.save(payload, length);
  } else if (value == hostTopic("event")) result = applyEvent(state_, payload, length, millis());
  else if (value == hostTopic("heartbeat")) result = applyHeartbeat(state_, payload, length, millis());
  else if (value == hostTopic("availability")) result = applyAvailability(state_, payload, length);
  if (result == ParseResult::INVALID) Serial.println("MQTT payload rejected");
}

void MqttTransport::telemetry(uint32_t now, ViewMode mode) {
  if (now - lastTelemetryMs_ < VIBEYE_TELEMETRY_MS) return;
  lastTelemetryMs_ = now;
  StaticJsonDocument<384> doc;
  doc["schema"] = 2; doc["device_id"] = config_->deviceId;
  doc["firmware"] = VIBEYE_FIRMWARE_VERSION; doc["protocol"] = VIBEYE_PROTOCOL_VERSION;
  doc["rssi"] = WiFi.RSSI(); doc["uptime_s"] = now / 1000;
  doc["free_heap"] = ESP.getFreeHeap(); doc["last_revision"] = state_.revision;
  doc["display_mode"] = static_cast<uint8_t>(mode);
  String payload; serializeJson(doc, payload);
  mqtt_.publish(deviceTopic("telemetry").c_str(), payload.c_str(), false);
}

void MqttTransport::loop(uint32_t now, bool networkReady, ViewMode mode) {
  if (!networkReady) { if (mqtt_.connected()) mqtt_.disconnect(); return; }
  if (!mqtt_.connected()) connect(now);
  if (mqtt_.connected()) { mqtt_.loop(); telemetry(now, mode); }
}

void MqttTransport::stop() {
  if (!mqtt_.connected() || !config_) return;
  StaticJsonDocument<192> offline;
  offline["schema"] = 2; offline["device_id"] = config_->deviceId; offline["status"] = "offline";
  String payload; serializeJson(offline, payload);
  mqtt_.publish(deviceTopic("availability").c_str(), payload.c_str(), true);
  mqtt_.disconnect();
}

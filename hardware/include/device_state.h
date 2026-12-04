#pragma once
#include <Arduino.h>
#include "config.h"

enum class ViewMode : uint8_t { OVERVIEW, LIST, DETAIL, USAGE, PET, DIAGNOSTICS, PROVISIONING, RESET_CONFIRM, PROTOCOL_ERROR };

struct UsageWindow {
  int16_t usedPct = -1;
  String resetsAt;
};

struct UsageState {
  String state = "unavailable";
  String observedAt;
  String dailyDate;
  int64_t dailyTokens = -1;
  UsageWindow fiveHour;
  UsageWindow weekly;
};

struct UiSession {
  String id;
  String provider;
  String status;
  String title;
  String project;
  String activity;
  String observedAt;
  bool attention = false;
  bool stale = false;
  int32_t tokens = -1;
  int32_t ttftMs = -1;
  int16_t contextPct = -1;
};

struct DeviceState {
  UiSession sessions[VIBEYE_MAX_SESSIONS];
  uint8_t sessionCount = 0;
  uint8_t selected = 0;
  uint32_t revision = 0;
  uint32_t lastEventRevision = 0;
  uint32_t lastHeartbeatMs = 0;
  uint32_t attentionUntilMs = 0;
  uint32_t lastSnapshotMs = 0;
  String attentionSessionId;
  String protocolError;
  String hostStatus = "offline";
  String hostId;
  String generatedAt;
  UsageState usage;
  ViewMode mode = ViewMode::OVERVIEW;
  ViewMode detailReturnMode = ViewMode::LIST;
  ViewMode resetReturnMode = ViewMode::OVERVIEW;
  bool dirty = true;
  bool loadedFromCache = false;

  bool hostStale(uint32_t now) const {
    return lastHeartbeatMs == 0 || now - lastHeartbeatMs > VIBEYE_HOST_STALE_MS;
  }
};

struct DeviceConfig {
  String wifiSsid;
  String wifiPassword;
  String brokerHost;
  uint16_t brokerPort = 1883;
  bool tls = false;
  String mqttUsername;
  String mqttPassword;
  String hostId;
  String deviceName = "Vibeye";
  String timezone = "UTC0";
  String otaManifestUrl;
  uint8_t brightness = 220;
  uint16_t sleepMinutes = 0;
  String deviceId;

  bool complete() const { return wifiSsid.length() && brokerHost.length() && hostId.length(); }
};

#include <ArduinoJson.h>
#include "protocol.h"

static bool schemaOk(JsonDocument &doc, DeviceState &state) {
  int schema = doc["schema"] | -1;
  if (schema == VIBEYE_PROTOCOL_VERSION) return true;
  state.protocolError = "protocol v" + String(schema) + " unsupported";
  state.mode = ViewMode::PROTOCOL_ERROR;
  state.dirty = true;
  return false;
}

String utf8Truncate(const String &text, size_t maxCodepoints) {
  size_t bytes = 0, points = 0;
  while (bytes < text.length() && points < maxCodepoints) {
    uint8_t lead = static_cast<uint8_t>(text[bytes]);
    size_t width = lead < 0x80 ? 1 : (lead & 0xE0) == 0xC0 ? 2 : (lead & 0xF0) == 0xE0 ? 3 : (lead & 0xF8) == 0xF0 ? 4 : 1;
    if (bytes + width > text.length()) break;
    bool valid = width == 1 || lead >= 0xC2;
    for (size_t i = 1; valid && i < width; ++i) valid = (static_cast<uint8_t>(text[bytes + i]) & 0xC0) == 0x80;
    bytes += valid ? width : 1;
    ++points;
  }
  if (bytes >= text.length()) return text;
  return text.substring(0, bytes) + "…";
}

ParseResult applySnapshot(DeviceState &state, const uint8_t *payload, size_t length) {
  if (length > 8192) return ParseResult::INVALID;
  DynamicJsonDocument doc(VIBEYE_MQTT_BUFFER);
  if (deserializeJson(doc, payload, length)) return ParseResult::INVALID;
  if (!schemaOk(doc, state)) return ParseResult::INCOMPATIBLE;
  uint32_t revision = doc["revision"] | 0;
  if (revision <= state.revision) return ParseResult::IGNORED;
  JsonArray items = doc["sessions"].as<JsonArray>();
  if (items.isNull()) return ParseResult::INVALID;
  state.sessionCount = 0;
  state.hostId = String(doc["host_id"] | "");
  state.generatedAt = String(doc["generated_at"] | "");
  for (JsonObject item : items) {
    if (state.sessionCount >= VIBEYE_MAX_SESSIONS) break;
    UiSession &session = state.sessions[state.sessionCount++];
    session.id = String(item["id"] | "");
    session.provider = utf8Truncate(String(item["provider"] | "unknown"), 16);
    session.status = String(item["status"] | "unknown");
    session.title = utf8Truncate(String(item["display_title"] | ""), 48);
    session.project = utf8Truncate(String(item["project"] | ""), 24);
    session.activity = utf8Truncate(String(item["activity"] | "unknown"), 32);
    session.observedAt = String(item["observed_at"] | "");
    session.attention = item["attention"] | false;
    session.stale = item["stale"] | false;
    session.tokens = item["metrics"]["tokens"] | -1;
    session.ttftMs = item["metrics"]["ttft_ms"] | -1;
    session.contextPct = item["metrics"]["context_pct"] | -1;
  }
  state.revision = revision;
  JsonObject usage = doc["usage"]["codex"].as<JsonObject>();
  state.usage.state = String(usage["state"] | "unavailable");
  state.usage.observedAt = String(usage["observed_at"] | "");
  state.usage.dailyDate = String(usage["daily"]["date"] | "");
  state.usage.dailyTokens = usage["daily"]["tokens"] | int64_t(-1);
  state.usage.fiveHour.usedPct = usage["five_hour"]["used_pct"] | -1;
  state.usage.fiveHour.resetsAt = String(usage["five_hour"]["resets_at"] | "");
  state.usage.weekly.usedPct = usage["weekly"]["used_pct"] | -1;
  state.usage.weekly.resetsAt = String(usage["weekly"]["resets_at"] | "");
  state.lastSnapshotMs = millis();
  if (state.selected >= state.sessionCount) state.selected = state.sessionCount ? state.sessionCount - 1 : 0;
  state.protocolError = "";
  if (state.mode == ViewMode::PROTOCOL_ERROR) state.mode = ViewMode::OVERVIEW;
  state.loadedFromCache = false;
  state.dirty = true;
  return ParseResult::APPLIED;
}

ParseResult applyEvent(DeviceState &state, const uint8_t *payload, size_t length, uint32_t now) {
  DynamicJsonDocument doc(1024);
  if (deserializeJson(doc, payload, length)) return ParseResult::INVALID;
  if (!schemaOk(doc, state)) return ParseResult::INCOMPATIBLE;
  uint32_t revision = doc["revision"] | 0;
  String eventId = String(doc["event_id"] | "");
  String sessionId = String(doc["session_id"] | "");
  if (!eventId.length() || revision < state.revision || revision <= state.lastEventRevision) return ParseResult::IGNORED;
  state.lastEventRevision = revision;
  state.attentionSessionId = sessionId;
  state.attentionUntilMs = now + 3000;
  state.dirty = true;
  return ParseResult::APPLIED;
}

ParseResult applyHeartbeat(DeviceState &state, const uint8_t *payload, size_t length, uint32_t now) {
  DynamicJsonDocument doc(512);
  if (deserializeJson(doc, payload, length)) return ParseResult::INVALID;
  if (!schemaOk(doc, state)) return ParseResult::INCOMPATIBLE;
  bool visibleChange = state.hostStatus != "online" || state.hostStale(now);
  state.lastHeartbeatMs = now;
  state.hostStatus = "online";
  if (visibleChange) state.dirty = true;
  return ParseResult::APPLIED;
}

ParseResult applyAvailability(DeviceState &state, const uint8_t *payload, size_t length) {
  DynamicJsonDocument doc(512);
  if (deserializeJson(doc, payload, length)) return ParseResult::INVALID;
  if (!schemaOk(doc, state)) return ParseResult::INCOMPATIBLE;
  String nextStatus = String(doc["status"] | "offline");
  if (nextStatus != state.hostStatus) {
    state.hostStatus = nextStatus;
    state.dirty = true;
  }
  return ParseResult::APPLIED;
}

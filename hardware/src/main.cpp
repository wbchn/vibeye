#include <Arduino.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <TFT_eSPI.h>
#include <WiFi.h>
#include "config.h"

TFT_eSPI tft;
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

struct UiSession {
  String source, status, title, updated;
  uint32_t age = 0;
};
UiSession sessions[VIBEYE_MAX_SESSIONS];
uint8_t sessionCount = 0;
uint32_t lastSnapshotMs = 0;
String availability = "offline";

uint16_t statusColor(const String &s) {
  if (s == "working") return TFT_CYAN;
  if (s == "waiting_user") return TFT_YELLOW;
  if (s == "waiting_permission") return TFT_RED;
  if (s == "completed") return TFT_GREEN;
  if (s == "failed") return TFT_MAGENTA;
  return TFT_DARKGREY;
}
const char *statusShort(const String &s) {
  if (s == "working") return "RUN";
  if (s == "waiting_user") return "USER";
  if (s == "waiting_permission") return "AUTH";
  if (s == "completed") return "DONE";
  if (s == "failed") return "FAIL";
  if (s == "idle") return "IDLE";
  return "?";
}
int statusRank(const String &s) {
  if (s == "waiting_permission") return 0;
  if (s == "waiting_user") return 1;
  if (s == "failed") return 2;
  if (s == "working") return 3;
  if (s == "completed") return 4;
  if (s == "idle") return 5;
  return 6;
}
void sortSessions() {
  for (uint8_t i = 1; i < sessionCount; ++i) {
    UiSession x = sessions[i]; int j = i - 1;
    while (j >= 0 && statusRank(sessions[j].status) > statusRank(x.status)) { sessions[j + 1] = sessions[j]; --j; }
    sessions[j + 1] = x;
  }
}
String shortText(String value, uint8_t maxChars) {
  value.replace("\n", " "); value.replace("\r", " ");
  if (value.length() > maxChars) value = value.substring(0, maxChars - 1) + "~";
  return value;
}
void drawHeader() {
  tft.fillRect(0, 0, VIBEYE_SCREEN_WIDTH, 28, TFT_NAVY);
  tft.setTextColor(TFT_WHITE, TFT_NAVY); tft.setTextSize(1); tft.setCursor(6, 6);
  tft.print("VIBEYE  "); tft.setTextColor(availability == "online" ? TFT_GREEN : TFT_RED, TFT_NAVY); tft.print(availability);
}
void drawScreen() {
  tft.fillScreen(TFT_BLACK); drawHeader();
  const int rowY = 31, rowH = 40;
  for (uint8_t i = 0; i < VIBEYE_MAX_SESSIONS; ++i) {
    int y = rowY + i * rowH;
    tft.drawFastHLine(0, y + rowH - 1, VIBEYE_SCREEN_WIDTH, TFT_DARKGREY);
    if (i >= sessionCount) continue;
    UiSession &s = sessions[i];
    tft.fillCircle(7, y + 13, 5, statusColor(s.status));
    tft.setTextColor(statusColor(s.status), TFT_BLACK); tft.setCursor(18, y + 4); tft.print(statusShort(s.status));
    tft.setTextColor(TFT_WHITE, TFT_BLACK); tft.setCursor(65, y + 4); tft.print(shortText(s.title.length() ? s.title : "(no title)", 24));
    tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK); tft.setCursor(18, y + 20); tft.print(shortText(s.source, 8));
    tft.setCursor(65, y + 20); tft.print(String(s.age) + "s");
  }
  int base = 278; tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK); tft.setCursor(6, base); tft.print("sessions: "); tft.print(sessionCount); tft.print("/6");
  tft.setCursor(6, base + 17); tft.print("MQTT "); tft.print(availability); tft.print("  "); tft.print((millis() - lastSnapshotMs) / 1000); tft.print("s");
}
void applySnapshot(const uint8_t *payload, unsigned int length) {
  DynamicJsonDocument doc(VIBEYE_MQTT_BUFFER);
  if (deserializeJson(doc, payload, length)) return;
  JsonArray arr = doc["sessions"].as<JsonArray>();
  sessionCount = 0;
  for (JsonObject obj : arr) {
    if (sessionCount >= VIBEYE_MAX_SESSIONS) break;
    UiSession &s = sessions[sessionCount++];
    s.source = obj["source"] | "?"; s.status = obj["status"] | "unknown";
    s.title = obj["title"] | obj["id"] | ""; s.updated = obj["updated_at"] | ""; s.age = obj["age_s"] | 0;
  }
  sortSessions(); lastSnapshotMs = millis(); drawScreen();
}
void mqttCallback(char *topic, uint8_t *payload, unsigned int length) {
  String t(topic); String prefix(VIBEYE_MQTT_TOPIC_PREFIX);
  if (t == prefix + "/availability") {
    String value; value.reserve(length); for (unsigned int i = 0; i < length; ++i) value += (char)payload[i];
    availability = (value == "online") ? "online" : "offline"; drawScreen(); return;
  }
  if (t == prefix + "/snapshot") applySnapshot(payload, length);
}
void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  WiFi.mode(WIFI_STA); WiFi.begin(VIBEYE_WIFI_SSID, VIBEYE_WIFI_PASSWORD);
  uint32_t started = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - started < 15000) { delay(250); }
}
void connectMqtt() {
  if (mqtt.connected() || WiFi.status() != WL_CONNECTED) return;
  if (mqtt.connect(VIBEYE_MQTT_CLIENT_ID, VIBEYE_MQTT_USERNAME, VIBEYE_MQTT_PASSWORD,
                   (String(VIBEYE_MQTT_TOPIC_PREFIX) + "/availability").c_str(), 1, true, "offline")) {
    mqtt.subscribe((String(VIBEYE_MQTT_TOPIC_PREFIX) + "/snapshot").c_str(), 1);
    mqtt.subscribe((String(VIBEYE_MQTT_TOPIC_PREFIX) + "/availability").c_str(), 1);
    availability = "online"; drawScreen();
  }
}
void setup() {
  Serial.begin(115200); delay(100);
  pinMode(VIBEYE_TFT_BL, OUTPUT); digitalWrite(VIBEYE_TFT_BL, VIBEYE_TFT_BACKLIGHT_ACTIVE_HIGH ? HIGH : LOW);
  tft.init(); tft.setRotation(VIBEYE_TFT_ROTATION); tft.fillScreen(TFT_BLACK); drawScreen();
  mqtt.setServer(VIBEYE_MQTT_HOST, VIBEYE_MQTT_PORT); mqtt.setCallback(mqttCallback); mqtt.setBufferSize(VIBEYE_MQTT_BUFFER);
}
void loop() {
  connectWiFi(); connectMqtt(); mqtt.loop();
  static uint32_t lastDraw = 0;
  if (millis() - lastDraw > 1000) { lastDraw = millis(); if (sessionCount) drawScreen(); }
  delay(10);
}

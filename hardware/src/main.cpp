#include <Arduino.h>
// 针对部分 ESP32 Core 版本，开启 USB_CDC 后需要显式引入 HWCDC
#if ARDUINO_USB_CDC_ON_BOOT
#include <HWCDC.h>
#endif
#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <TFT_eSPI.h>
#include <WiFi.h>
#include "config.h"

TFT_eSPI tft;
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

constexpr int HEADER_H = 27;
constexpr int ROW_Y = HEADER_H;
constexpr int ROW_H = 28;
constexpr int FOOTER_Y = ROW_Y + ROW_H * VIBEYE_MAX_SESSIONS;
constexpr int KEYBAR_X = VIBEYE_SCREEN_WIDTH - VIBEYE_KEYBAR_WIDTH;
constexpr int CONTENT_W = VIBEYE_SCREEN_WIDTH - VIBEYE_KEYBAR_WIDTH;
constexpr uint32_t AGE_REFRESH_MS = 1000;
constexpr uint32_t BLINK_HALF_PERIOD_MS = 800;

struct UiSession {
  String id, source, status, title, updated;
  uint32_t age = 0;
};

UiSession sessions[VIBEYE_MAX_SESSIONS];
uint8_t sessionCount = 0;
uint32_t lastSnapshotMs = 0;
uint32_t lastAgeRefreshMs = 0;
uint32_t lastBlinkMs = 0;
bool blinkPhase = false;
bool screenDirty = true;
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

bool isAttentionStatus(const String &s) {
  return s == "waiting_user" || s == "waiting_permission";
}

uint16_t rowBaseColor(uint8_t index) {
  return (index % 2 == 0) ? TFT_BLACK : 0x1082;  // subtle blue-grey zebra stripe
}

uint16_t attentionColor(const String &status) {
  // Dark amber/red-brown keeps white text readable while making the row visible.
  return status == "waiting_permission" ? 0x5100 : 0x6200;
}

uint16_t rowColor(uint8_t index, const String &status) {
  if (isAttentionStatus(status) && blinkPhase) return attentionColor(status);
  return rowBaseColor(index);
}

void sortSessions() {
  for (uint8_t i = 1; i < sessionCount; ++i) {
    UiSession x = sessions[i];
    int j = i - 1;
    while (j >= 0 && statusRank(sessions[j].status) > statusRank(x.status)) {
      sessions[j + 1] = sessions[j];
      --j;
    }
    sessions[j + 1] = x;
  }
}

String shortText(String value, uint8_t maxChars) {
  value.replace("\n", " ");
  value.replace("\r", " ");
  if (value.length() > maxChars) value = value.substring(0, maxChars - 1) + "~";
  return value;
}

void drawHeader() {
  tft.fillRect(0, 0, CONTENT_W, HEADER_H, TFT_NAVY);
  tft.setTextSize(1);
  tft.setTextColor(TFT_WHITE, TFT_NAVY);
  tft.setCursor(6, 5);
  tft.print("VIBEYE");
  tft.setTextColor(availability == "online" ? TFT_GREEN : TFT_RED, TFT_NAVY);
  tft.setCursor(58, 5);
  tft.print(availability);
  tft.setTextColor(TFT_LIGHTGREY, TFT_NAVY);
  tft.setCursor(150, 5);
  tft.print("snap ");
  tft.print((millis() - lastSnapshotMs) / 1000);
  tft.print("s");
}

void drawTriangle(int x, int y, bool up, uint16_t color) {
  if (up) {
    tft.fillTriangle(x, y + 1, x - 7, y + 10, x + 7, y + 10, color);
  } else {
    tft.fillTriangle(x - 7, y, x + 7, y, x, y + 9, color);
  }
}

void drawKeyBar() {
  tft.fillRect(KEYBAR_X, 0, VIBEYE_KEYBAR_WIDTH, VIBEYE_SCREEN_HEIGHT, 0x18E3);
  tft.drawFastVLine(KEYBAR_X, 0, VIBEYE_SCREEN_HEIGHT, TFT_DARKGREY);
  const int centerX = KEYBAR_X + VIBEYE_KEYBAR_WIDTH / 2;
  const int slotH = VIBEYE_SCREEN_HEIGHT / 3;
  drawTriangle(centerX, 28, true, TFT_WHITE);
  tft.drawCircle(centerX, slotH + slotH / 2 - 1, 7, TFT_WHITE);
  tft.fillCircle(centerX, slotH + slotH / 2 - 1, 2, TFT_WHITE);
  drawTriangle(centerX, slotH * 2 + 28, false, TFT_WHITE);
  tft.drawFastHLine(KEYBAR_X + 5, slotH, VIBEYE_KEYBAR_WIDTH - 10, TFT_DARKGREY);
  tft.drawFastHLine(KEYBAR_X + 5, slotH * 2, VIBEYE_KEYBAR_WIDTH - 10, TFT_DARKGREY);
}

void drawSessionRow(uint8_t index) {
  const int y = ROW_Y + index * ROW_H;
  const uint16_t bg = (index < sessionCount) ? rowColor(index, sessions[index].status) : rowBaseColor(index);
  tft.fillRect(0, y, CONTENT_W, ROW_H, bg);
  tft.drawFastHLine(0, y + ROW_H - 1, CONTENT_W, TFT_DARKGREY);
  if (index >= sessionCount) return;

  UiSession &s = sessions[index];
  const uint16_t color = statusColor(s.status);
  tft.fillCircle(8, y + 13, 5, color);
  tft.setTextSize(1);
  tft.setTextColor(color, bg);
  tft.setCursor(18, y + 4);
  tft.print(statusShort(s.status));

  tft.setTextColor(TFT_WHITE, bg);
  tft.setCursor(53, y + 4);
  tft.print(shortText(s.title.length() ? s.title : s.id, 26));

  tft.setTextColor(TFT_LIGHTGREY, bg);
  tft.setCursor(18, y + 20);
  tft.print(shortText(s.source, 8));
  tft.setCursor(53, y + 20);
  tft.print(String(s.age) + "s");
}

void drawFooter() {
  tft.fillRect(0, FOOTER_Y, CONTENT_W, VIBEYE_SCREEN_HEIGHT - FOOTER_Y, TFT_BLACK);
  tft.drawFastHLine(0, FOOTER_Y, CONTENT_W, TFT_DARKGREY);
  tft.setTextSize(1);
  tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  tft.setCursor(6, FOOTER_Y + 7);
  tft.print("S ");
  tft.print(sessionCount);
  tft.print("/");
  tft.print(VIBEYE_MAX_SESSIONS);
  tft.setCursor(54, FOOTER_Y + 7);
  tft.print("MQTT ");
  tft.print(availability);
}

void drawScreen() {
  tft.fillScreen(TFT_BLACK);
  drawHeader();
  for (uint8_t i = 0; i < VIBEYE_MAX_SESSIONS; ++i) drawSessionRow(i);
  drawFooter();
  drawKeyBar();
}

void refreshSessionRows() {
  for (uint8_t i = 0; i < VIBEYE_MAX_SESSIONS; ++i) drawSessionRow(i);
}

void refreshAttentionRows() {
  for (uint8_t i = 0; i < sessionCount; ++i) {
    if (isAttentionStatus(sessions[i].status)) drawSessionRow(i);
  }
}

void applySnapshot(const uint8_t *payload, unsigned int length) {
  DynamicJsonDocument doc(VIBEYE_MQTT_BUFFER);
  if (deserializeJson(doc, payload, length)) return;
  JsonArray arr = doc["sessions"].as<JsonArray>();
  sessionCount = 0;
  for (JsonObject obj : arr) {
    if (sessionCount >= VIBEYE_MAX_SESSIONS) break;
    UiSession &s = sessions[sessionCount++];
    s.id = obj["id"] | "";
    s.source = obj["source"] | "?";
    s.status = obj["status"] | "unknown";
    s.title = obj["title"] | s.id;
    s.updated = obj["updated_at"] | "";
    s.age = obj["age_s"] | 0;
  }
  sortSessions();
  lastSnapshotMs = millis();
  screenDirty = true;
}

void handleEvent(const uint8_t *payload, unsigned int length) {
  DynamicJsonDocument doc(1024);
  if (deserializeJson(doc, payload, length)) return;
  const char *status = doc["status"] | "";
  if (String(status) == "waiting_user" || String(status) == "waiting_permission") {
    blinkPhase = true;
    screenDirty = true;
  }
}

void mqttCallback(char *topic, uint8_t *payload, unsigned int length) {
  String t(topic);
  String prefix(VIBEYE_MQTT_TOPIC_PREFIX);
  if (t == prefix + "/availability") {
    String value;
    value.reserve(length);
    for (unsigned int i = 0; i < length; ++i) value += (char)payload[i];
    availability = (value == "online") ? "online" : "offline";
    screenDirty = true;
    return;
  }
  if (t == prefix + "/snapshot") applySnapshot(payload, length);
  if (t == prefix + "/event") handleEvent(payload, length);
}

void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  WiFi.mode(WIFI_STA);
  WiFi.begin(VIBEYE_WIFI_SSID, VIBEYE_WIFI_PASSWORD);
  uint32_t started = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - started < 15000) delay(250);
}

void connectMqtt() {
  if (mqtt.connected() || WiFi.status() != WL_CONNECTED) return;
  if (mqtt.connect(VIBEYE_MQTT_CLIENT_ID, VIBEYE_MQTT_USERNAME, VIBEYE_MQTT_PASSWORD,
                   (String(VIBEYE_MQTT_TOPIC_PREFIX) + "/availability").c_str(), 1, true, "offline")) {
    mqtt.subscribe((String(VIBEYE_MQTT_TOPIC_PREFIX) + "/snapshot").c_str(), 1);
    mqtt.subscribe((String(VIBEYE_MQTT_TOPIC_PREFIX) + "/availability").c_str(), 1);
    mqtt.subscribe((String(VIBEYE_MQTT_TOPIC_PREFIX) + "/event").c_str(), 1);
    availability = "online";
    screenDirty = true;
  }
}

void setup() {
  Serial.begin(115200);
  delay(100);
  pinMode(VIBEYE_TFT_BL, OUTPUT);
  digitalWrite(VIBEYE_TFT_BL, VIBEYE_TFT_BACKLIGHT_ACTIVE_HIGH ? HIGH : LOW);
  
  pinMode(UP_BUTTON_PIN, INPUT_PULLUP);
  pinMode(OK_BUTTON_PIN, INPUT_PULLUP);
  pinMode(DOWN_BUTTON_PIN, INPUT_PULLUP);

  tft.init();
  tft.setRotation(VIBEYE_TFT_ROTATION);
  // This panel's native scan direction mirrors the landscape X axis. Keep
  // rotation 1 and flip the corresponding ST7789 row-order bit.
  tft.writecommand(TFT_MADCTL);
  tft.writedata(TFT_MAD_MX | TFT_MAD_MY | TFT_MAD_MV | TFT_MAD_COLOR_ORDER);
  lastSnapshotMs = millis();
  drawScreen();
  mqtt.setServer(VIBEYE_MQTT_HOST, VIBEYE_MQTT_PORT);
  mqtt.setCallback(mqttCallback);
  mqtt.setBufferSize(VIBEYE_MQTT_BUFFER);
}

void loop() {
  connectWiFi();
  connectMqtt();
  mqtt.loop();

  const uint32_t now = millis();
  if (screenDirty) {
    screenDirty = false;
    drawScreen();
  }
  if (now - lastBlinkMs >= BLINK_HALF_PERIOD_MS) {
    lastBlinkMs = now;
    blinkPhase = !blinkPhase;
    if (sessionCount) refreshAttentionRows();
  }
  if (now - lastAgeRefreshMs >= AGE_REFRESH_MS) {
    lastAgeRefreshMs = now;
    if (sessionCount) refreshSessionRows();
    drawHeader();
  }
  delay(10);
}

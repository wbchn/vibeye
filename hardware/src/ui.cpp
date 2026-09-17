#include "board_pins.h"
#include "input_controller.h"
#include "protocol.h"
#include "ui.h"

uint16_t Ui::statusColor(const String &status) const {
  if (status == "working") return TFT_CYAN;
  if (status == "waiting_user") return TFT_YELLOW;
  if (status == "waiting_permission") return TFT_RED;
  if (status == "completed") return TFT_GREEN;
  if (status == "failed") return TFT_MAGENTA;
  return TFT_DARKGREY;
}

void Ui::begin() {
  pinMode(VIBEYE_TFT_BL, OUTPUT);
  digitalWrite(VIBEYE_TFT_BL, VIBEYE_TFT_BACKLIGHT_ACTIVE_HIGH ? HIGH : LOW);
  tft_.init(); tft_.setRotation(VIBEYE_TFT_ROTATION);
  tft_.writecommand(TFT_MADCTL);
  tft_.writedata(TFT_MAD_MX | TFT_MAD_MY | TFT_MAD_MV | TFT_MAD_COLOR_ORDER);
  tft_.fillScreen(TFT_BLACK);
  font_.begin(tft_);
  font_.setFontMode(0);
  font_.setFontDirection(0);
  // WenQuanYi GB2312 is compiled into firmware: common Simplified Chinese is
  // rendered as bitmap glyphs and unsupported characters become '?'.
  font_.setFont(u8g2_font_wqy12_t_gb2312a);
}

void Ui::setBrightness(uint8_t value) {
  brightness_ = value;
  analogWrite(VIBEYE_TFT_BL, VIBEYE_TFT_BACKLIGHT_ACTIVE_HIGH ? value : 255 - value);
}

void Ui::setSleeping(bool sleeping) {
  if (sleeping_ == sleeping) return;
  sleeping_ = sleeping;
  analogWrite(VIBEYE_TFT_BL, VIBEYE_TFT_BACKLIGHT_ACTIVE_HIGH ? (sleeping ? 0 : brightness_) : (sleeping ? 255 : 255 - brightness_));
  if (!sleeping) state_.dirty = true;
}

void Ui::text(const String &value, int16_t x, int16_t y, uint16_t color, uint8_t maxPoints, uint16_t background) {
  String safe = utf8Truncate(value, maxPoints);
  String rendered;
  for (size_t i = 0; i < safe.length();) {
    uint8_t lead = static_cast<uint8_t>(safe[i]);
    size_t width = lead < 0x80 ? 1 : (lead & 0xE0) == 0xC0 ? 2 : (lead & 0xF0) == 0xE0 ? 3 : 4;
    String glyph = safe.substring(i, min(i + width, safe.length()));
    rendered += font_.getUTF8Width(glyph.c_str()) > 0 ? glyph : String("?");
    i += width;
  }
  font_.setForegroundColor(color); font_.setBackgroundColor(background);
  font_.setCursor(x, y + 12); font_.print(rendered);
}

void Ui::drawHeader(uint32_t now, bool wifi, bool mqtt) {
  tft_.fillRect(0, 0, 320, 26, TFT_NAVY);
  tft_.setTextColor(TFT_WHITE, TFT_NAVY); tft_.setCursor(5, 8); tft_.print("VIBEYE v2");
  tft_.setTextColor(wifi ? TFT_GREEN : TFT_RED, TFT_NAVY); tft_.setCursor(86, 8); tft_.print(wifi ? "WiFi" : "NO WIFI");
  tft_.setTextColor(mqtt ? TFT_GREEN : TFT_RED, TFT_NAVY); tft_.setCursor(142, 8); tft_.print(mqtt ? "MQTT" : "NO MQTT");
  bool stale = state_.hostStale(now) || state_.hostStatus != "online";
  tft_.setTextColor(stale ? TFT_ORANGE : TFT_GREEN, TFT_NAVY); tft_.setCursor(220, 8); tft_.print(stale ? "HOST STALE" : "HOST LIVE");
}

void Ui::drawList() {
  for (uint8_t i = 0; i < VIBEYE_MAX_SESSIONS; ++i) {
    int y = 28 + i * 32;
    uint16_t bg = i == state_.selected ? 0x2945 : (i % 2 ? 0x1082 : TFT_BLACK);
    tft_.fillRect(0, y, 320, 31, bg);
    if (i >= state_.sessionCount) continue;
    UiSession &s = state_.sessions[i];
    tft_.fillCircle(8, y + 10, 5, statusColor(s.status));
    text(s.title.length() ? s.title : s.id, 18, y + 1, TFT_WHITE, 34, bg);
    text(s.provider + "  " + s.activity, 18, y + 15, TFT_LIGHTGREY, 42, bg);
  }
  tft_.setTextColor(TFT_LIGHTGREY, TFT_BLACK); tft_.setCursor(4, 225); tft_.print("UP/DOWN select  OK detail  hold OK pet");
}

void Ui::drawDetail() {
  if (!state_.sessionCount) { text("No sessions", 12, 50, TFT_LIGHTGREY, 32); return; }
  UiSession &s = state_.sessions[state_.selected];
  text(s.title, 12, 42, TFT_WHITE, 48); text(s.provider + " / " + s.status, 12, 68, statusColor(s.status), 40);
  text(s.project, 12, 94, TFT_LIGHTGREY, 24); text(s.activity, 12, 120, TFT_LIGHTGREY, 32);
  text("tokens " + String(s.tokens) + "  context " + String(s.contextPct) + "%", 12, 146, TFT_LIGHTGREY, 38);
  text(s.observedAt, 12, 172, TFT_LIGHTGREY, 36); text("OK back", 12, 218, TFT_DARKGREY, 20);
}

void Ui::drawPet(uint32_t now) {
  bool offline = state_.hostStale(now) || state_.hostStatus != "online";
  String status = offline || !state_.sessionCount ? "offline" : state_.sessions[0].status;
  uint16_t color = offline ? TFT_DARKGREY : statusColor(status);
  tft_.fillCircle(160, 120, 62, color); tft_.fillCircle(138, 104, 7, TFT_BLACK); tft_.fillCircle(182, 104, 7, TFT_BLACK);
  bool celebrating = status == "completed" && now - state_.lastSnapshotMs < 5000;
  if (celebrating) { tft_.fillCircle(128, 76, 8, TFT_YELLOW); tft_.fillCircle(198, 70, 6, TFT_YELLOW); }
  if (status == "failed" || status == "waiting_permission") tft_.drawLine(140, 148, 180, 136, TFT_BLACK);
  else if (offline) { tft_.drawFastHLine(140, 142, 40, TFT_BLACK); text("z z", 210, 66, TFT_LIGHTGREY, 5); }
  else tft_.drawLine(140, 136, 160, 148, TFT_BLACK), tft_.drawLine(160, 148, 180, 136, TFT_BLACK);
  text(offline ? "offline / sleeping" : status, 104, 198, TFT_WHITE, 24);
}

void Ui::drawReset() {
  text("Clear network configuration?", 40, 72, TFT_YELLOW, 34);
  text("OK confirm", 92, 120, TFT_RED, 20); text("UP/DOWN cancel", 82, 154, TFT_LIGHTGREY, 24);
}

void Ui::drawDiagnostics(uint32_t now) {
  text("Device diagnostics", 12, 40, TFT_WHITE, 28);
  text("revision " + String(state_.revision), 12, 68, TFT_LIGHTGREY, 28);
  text("sessions " + String(state_.sessionCount), 12, 92, TFT_LIGHTGREY, 28);
  text("free heap " + String(ESP.getFreeHeap()), 12, 116, TFT_LIGHTGREY, 28);
  text("host " + state_.hostStatus + (state_.hostStale(now) ? " stale" : " live"), 12, 140, TFT_LIGHTGREY, 32);
  text(state_.loadedFromCache ? "source cache" : "source MQTT", 12, 164, TFT_LIGHTGREY, 28);
  text("OK back", 12, 218, TFT_DARKGREY, 20);
}

void Ui::drawProtocolError() { text("Protocol incompatible", 54, 72, TFT_RED, 30); text(state_.protocolError, 40, 112, TFT_WHITE, 36); }

void Ui::drawAttention() {
  if (millis() >= state_.attentionUntilMs) return;
  tft_.fillRect(24, 78, 272, 76, TFT_RED);
  tft_.setTextColor(TFT_WHITE, TFT_RED); tft_.setCursor(42, 96); tft_.print("ATTENTION");
  tft_.setCursor(42, 122); tft_.print(utf8Truncate(state_.attentionSessionId, 30));
}

void Ui::draw(uint32_t now, bool wifi, bool mqtt) {
  tft_.fillScreen(TFT_BLACK); drawHeader(now, wifi, mqtt);
  if (state_.mode == ViewMode::LIST) drawList();
  else if (state_.mode == ViewMode::DETAIL) drawDetail();
  else if (state_.mode == ViewMode::PET) drawPet(now);
  else if (state_.mode == ViewMode::DIAGNOSTICS) drawDiagnostics(now);
  else if (state_.mode == ViewMode::RESET_CONFIRM) drawReset();
  else drawProtocolError();
  drawAttention();
}

void Ui::loop(uint32_t now, bool wifi, bool mqtt) {
  if (sleeping_) return;
  bool stale = state_.hostStale(now);
  bool animation = state_.mode == ViewMode::PET || now < state_.attentionUntilMs;
  if (stale != lastStale_) { state_.dirty = true; lastStale_ = stale; }
  if (state_.dirty || (animation && now - lastFrameMs_ >= 500)) {
    state_.dirty = false; lastFrameMs_ = now; draw(now, wifi, mqtt);
  }
}

void Ui::handleNavigation(int rawAction) {
  InputAction action = static_cast<InputAction>(rawAction);
  if (state_.mode == ViewMode::PROTOCOL_ERROR && action != InputAction::ENTER_RESET) return;
  if (action == InputAction::UP && state_.selected) --state_.selected;
  else if (action == InputAction::DOWN && state_.selected + 1 < state_.sessionCount) ++state_.selected;
  else if (action == InputAction::OK) {
    if (state_.mode == ViewMode::DETAIL) state_.mode = ViewMode::LIST;
    else if (state_.mode == ViewMode::PET) state_.mode = ViewMode::DIAGNOSTICS;
    else if (state_.mode == ViewMode::DIAGNOSTICS) state_.mode = ViewMode::PET;
    else state_.mode = ViewMode::DETAIL;
  }
  else if (action == InputAction::TOGGLE_PET) state_.mode = state_.mode == ViewMode::PET ? ViewMode::LIST : ViewMode::PET;
  else if (action == InputAction::ENTER_RESET) state_.mode = ViewMode::RESET_CONFIRM;
  else if (action == InputAction::CANCEL_RESET) state_.mode = ViewMode::LIST;
  state_.dirty = action != InputAction::NONE;
}

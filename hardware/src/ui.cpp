#include "board_pins.h"
#include "input_controller.h"
#include "protocol.h"
#include "ui.h"

namespace {
constexpr int16_t kHeaderHeight = 16;
constexpr int16_t kHeaderTextY = 4;
constexpr int16_t kFooterY = 224;
constexpr int16_t kFooterHeight = 16;
constexpr int16_t kFooterTextY = 225;
constexpr int16_t kFooterDotsY = 232;
}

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
  frame_.setColorDepth(8);
  frameBuffered_ = frame_.createSprite(VIBEYE_SCREEN_WIDTH, VIBEYE_SCREEN_HEIGHT) != nullptr;
  if (frameBuffered_) {
    canvas_ = &frame_;
    Serial.printf("display: framebuffer=%u bytes free_heap=%u\n",
      VIBEYE_SCREEN_WIDTH * VIBEYE_SCREEN_HEIGHT, ESP.getFreeHeap());
  } else {
    Serial.println("display: framebuffer allocation failed; using direct rendering");
  }
  font_.begin(*canvas_);
  font_.setFontMode(0);
  font_.setFontDirection(0);
  // WenQuanYi GB2312 is compiled into firmware: common Simplified Chinese is
  // rendered as bitmap glyphs and unsupported characters become '?'.
  font_.setFont(u8g2_font_wqy12_t_gb2312a);
  // Always show the initial offline state before provisioning, Wi-Fi, or MQTT
  // can produce a state transition. This also gives immediate display feedback.
  draw(millis(), false, false);
  state_.dirty = false;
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
    String resolved = font_.getUTF8Width(glyph.c_str()) > 0 ? glyph : String("?");
    String candidate = rendered + resolved;
    if (font_.getUTF8Width(candidate.c_str()) > 318 - x) {
      String ellipsis = font_.getUTF8Width("…") > 0 ? String("…") : String("~");
      if (font_.getUTF8Width((rendered + ellipsis).c_str()) <= 318 - x) rendered += ellipsis;
      break;
    }
    rendered = candidate;
    i += width;
  }
  font_.setForegroundColor(color); font_.setBackgroundColor(background);
  font_.setCursor(x, y + 12); font_.print(rendered);
}

void Ui::textRight(const String &value, int16_t right, int16_t left, int16_t y,
                   uint16_t color, uint8_t maxPoints, uint16_t background) {
  String safe = utf8Truncate(value, maxPoints);
  String rendered;
  for (size_t i = 0; i < safe.length();) {
    uint8_t lead = static_cast<uint8_t>(safe[i]);
    size_t width = lead < 0x80 ? 1 : (lead & 0xE0) == 0xC0 ? 2 : (lead & 0xF0) == 0xE0 ? 3 : 4;
    String glyph = safe.substring(i, min(i + width, safe.length()));
    rendered += font_.getUTF8Width(glyph.c_str()) > 0 ? glyph : String("?");
    i += width;
  }

  int16_t available = right > left ? right - left : 0;
  String ellipsis = font_.getUTF8Width("…") > 0 ? String("…") : String("~");
  bool clipped = false;
  while (rendered.length() && font_.getUTF8Width((clipped ? ellipsis + rendered : rendered).c_str()) > available) {
    uint8_t lead = static_cast<uint8_t>(rendered[0]);
    size_t width = lead < 0x80 ? 1 : (lead & 0xE0) == 0xC0 ? 2 : (lead & 0xF0) == 0xE0 ? 3 : 4;
    rendered = rendered.substring(min(width, rendered.length()));
    clipped = true;
  }
  if (clipped) rendered = ellipsis + rendered;
  int16_t x = right - font_.getUTF8Width(rendered.c_str());
  font_.setForegroundColor(color); font_.setBackgroundColor(background);
  font_.setCursor(x < left ? left : x, y + 12); font_.print(rendered);
}

void Ui::drawHeader(uint32_t now, bool wifi, bool mqtt) {
  canvas_->fillRect(0, 0, 320, kHeaderHeight, TFT_NAVY);
  const char *page = state_.mode == ViewMode::OVERVIEW ? "OVERVIEW" : state_.mode == ViewMode::LIST ? "TASKS" :
    state_.mode == ViewMode::DETAIL ? "DETAIL" : state_.mode == ViewMode::USAGE ? "USAGE" :
    state_.mode == ViewMode::PET ? "PET" : state_.mode == ViewMode::DIAGNOSTICS ? "DEVICE" : "VIBEYE";
  canvas_->setTextColor(TFT_WHITE, TFT_NAVY); canvas_->setCursor(5, kHeaderTextY); canvas_->print(page);
  canvas_->setTextColor(wifi ? TFT_GREEN : TFT_RED, TFT_NAVY); canvas_->setCursor(92, kHeaderTextY); canvas_->print(wifi ? "W" : "-");
  canvas_->setTextColor(mqtt ? TFT_GREEN : TFT_RED, TFT_NAVY); canvas_->setCursor(108, kHeaderTextY); canvas_->print(mqtt ? "M" : "-");
  bool stale = state_.hostStale(now) || state_.hostStatus != "online";
  const char *connection = !wifi ? "WIFI DOWN" : !mqtt ? "MQTT DOWN" : stale ? "HOST STALE" : "HOST LIVE";
  bool healthy = wifi && mqtt && !stale;
  canvas_->setTextColor(healthy ? TFT_GREEN : TFT_ORANGE, TFT_NAVY); canvas_->setCursor(216, kHeaderTextY); canvas_->print(connection);
}

void Ui::drawProgress(const String &label, int16_t value, int16_t y, uint16_t color) {
  text(label, 14, y, TFT_LIGHTGREY, 18);
  canvas_->drawRect(118, y + 1, 150, 12, TFT_DARKGREY);
  if (value >= 0) canvas_->fillRect(120, y + 3, constrain(value, 0, 100) * 146 / 100, 8, color);
  text(value < 0 ? "N/A" : String(value) + "%", 274, y, value < 0 ? TFT_DARKGREY : TFT_WHITE, 5);
}

void Ui::drawOverview(uint32_t now) {
  bool offline = state_.hostStale(now) || state_.hostStatus != "online";
  uint16_t panel = offline ? 0x2104 : (state_.sessionCount ? statusColor(state_.sessions[0].status) : TFT_DARKGREY);
  canvas_->fillRoundRect(8, 22, 304, 70, 7, panel);
  if (state_.sessionCount) {
    UiSession &s = state_.sessions[0];
    text(s.status, 18, 27, TFT_BLACK, 22, panel);
    textRight(s.provider, 302, 168, 27, TFT_BLACK, 16, panel);
    text(s.title.length() ? s.title : s.id, 18, 59, TFT_BLACK, 36, panel);
  } else text(offline ? "Host offline / cached" : "No active sessions", 18, 51, TFT_BLACK, 38, panel);
  const char *states[] = {"AUTH", "USER", "FAIL", "RUN", "DONE", "IDLE"};
  const char *values[] = {"waiting_permission", "waiting_user", "failed", "working", "completed", "idle"};
  for (uint8_t i = 0; i < 6; ++i) {
    uint8_t count = 0; for (uint8_t j = 0; j < state_.sessionCount; ++j) if (state_.sessions[j].status == values[i]) ++count;
    int x = 8 + (i % 3) * 102, y = 100 + (i / 3) * 31;
    canvas_->fillRoundRect(x, y, 96, 25, 4, 0x1082);
    text(String(states[i]) + " " + String(count), x + 7, y + 5, statusColor(values[i]), 12, 0x1082);
  }
  drawProgress("5 hour", state_.usage.fiveHour.usedPct, 184, TFT_CYAN);
}

void Ui::drawList() {
  for (uint8_t i = 0; i < VIBEYE_MAX_SESSIONS; ++i) {
    int y = 18 + i * 34;
    uint16_t bg = i == state_.selected ? 0x2945 : (i % 2 ? 0x1082 : TFT_BLACK);
    canvas_->fillRect(0, y, 320, 33, bg);
    if (i >= state_.sessionCount) continue;
    UiSession &s = state_.sessions[i];
    canvas_->fillCircle(8, y + 10, 5, statusColor(s.status));
    text(s.title.length() ? s.title : s.id, 18, y + 1, TFT_WHITE, 34, bg);
    text(s.provider + "  " + s.activity, 18, y + 16, TFT_LIGHTGREY, 42, bg);
  }
}

void Ui::drawDetail() {
  if (!state_.sessionCount) { text("No sessions", 12, 50, TFT_LIGHTGREY, 32); return; }
  UiSession &s = state_.sessions[state_.selected];
  text(s.title, 12, 30, TFT_WHITE, 48); text(s.provider + " / " + s.status, 12, 56, statusColor(s.status), 40);
  text(s.project, 12, 82, TFT_LIGHTGREY, 24); text(s.activity, 12, 108, TFT_LIGHTGREY, 32);
  text("tokens " + String(s.tokens < 0 ? "N/A" : String(s.tokens)) + "  context " + (s.contextPct < 0 ? String("N/A") : String(s.contextPct) + "%"), 12, 134, TFT_LIGHTGREY, 38);
  text(s.observedAt, 12, 160, TFT_LIGHTGREY, 36); text("OK back", 12, kFooterTextY, TFT_DARKGREY, 20);
}

void Ui::drawUsage() {
  text("Codex quota", 14, 28, TFT_WHITE, 28);
  text("source " + state_.usage.state, 14, 50, state_.usage.state == "available" ? TFT_GREEN : TFT_ORANGE, 30);
  drawProgress("5 hour", state_.usage.fiveHour.usedPct, 82, TFT_CYAN);
  text(state_.usage.fiveHour.resetsAt.length() ? "reset " + state_.usage.fiveHour.resetsAt : "reset unavailable", 14, 103, TFT_LIGHTGREY, 40);
  drawProgress("7 day", state_.usage.weekly.usedPct, 138, TFT_MAGENTA);
  text(state_.usage.weekly.resetsAt.length() ? "reset " + state_.usage.weekly.resetsAt : "reset unavailable", 14, 159, TFT_LIGHTGREY, 40);
  if (state_.sessionCount) {
    UiSession &s = state_.sessions[state_.selected];
    text("task " + String(s.tokens < 0 ? 0 : s.tokens) + " tok", 14, 194, TFT_LIGHTGREY, 28);
    if (s.contextPct >= 0) text("context " + String(s.contextPct) + "%", 190, 194, TFT_LIGHTGREY, 18);
  }
}

void Ui::drawPet(uint32_t now) {
  bool offline = state_.hostStale(now) || state_.hostStatus != "online";
  String status = offline || !state_.sessionCount ? "offline" : state_.sessions[0].status;
  uint16_t color = offline ? TFT_DARKGREY : statusColor(status);
  bool frame = (now / 500) % 2;
  canvas_->fillCircle(160, 120, 62, color); canvas_->fillCircle(138, 104, 7, TFT_BLACK); canvas_->fillCircle(182, 104, 7, TFT_BLACK);
  bool celebrating = status == "completed" && now - state_.lastSnapshotMs < 5000;
  if (celebrating) { canvas_->fillCircle(128, 76, 8, TFT_YELLOW); canvas_->fillCircle(198, 70, 6, TFT_YELLOW); }
  if (status == "failed" || status == "waiting_permission") canvas_->drawLine(140, 148, 180, 136, TFT_BLACK);
  else if (offline) { canvas_->drawFastHLine(140, 142, 40, TFT_BLACK); text("z z", 210, 66, TFT_LIGHTGREY, 5); }
  else canvas_->drawLine(140, 136, 160, 148, TFT_BLACK), canvas_->drawLine(160, 148, 180, 136, TFT_BLACK);
  if (!offline && status == "working") {
    canvas_->drawLine(102, 120, frame ? 78 : 88, frame ? 92 : 148, TFT_CYAN);
    canvas_->drawLine(218, 120, frame ? 242 : 232, frame ? 148 : 92, TFT_CYAN);
  } else if (!offline && status == "waiting_user") {
    canvas_->drawCircle(224, 92, frame ? 12 : 8, TFT_YELLOW); canvas_->drawCircle(224, 92, frame ? 20 : 15, TFT_YELLOW);
  } else if (!offline && status == "waiting_permission") {
    text("!", 154, 48, frame ? TFT_WHITE : TFT_RED, 1);
  }
  text(offline ? "offline / sleeping" : status, 104, 201, TFT_WHITE, 24);
}

void Ui::drawReset() {
  text("Clear network configuration?", 40, 72, TFT_YELLOW, 34);
  text("OK confirm", 92, 120, TFT_RED, 20); text("UP/DOWN cancel", 82, 154, TFT_LIGHTGREY, 24);
}

void Ui::drawDeviceButton(const String &label, int16_t x, bool selected) {
  uint16_t background = selected ? TFT_DARKCYAN : 0x1082;
  canvas_->fillRoundRect(x, 181, 140, 31, 5, background);
  text(label, x + 50, 189, selected ? TFT_WHITE : TFT_LIGHTGREY, 8, background);
}

void Ui::drawDiagnostics(uint32_t now, bool wifi, bool mqtt) {
  String ssid = config_.wifiSsid.length() ? config_.wifiSsid : "not saved";
  text("WiFi " + ssid, 12, 24, TFT_WHITE, 38);
  text(String("network ") + (wifi ? "connected" : "disconnected"), 12, 47, wifi ? TFT_GREEN : TFT_ORANGE, 34);
  text(String("MQTT ") + (mqtt ? "connected" : "disconnected"), 12, 70, mqtt ? TFT_GREEN : TFT_ORANGE, 34);
  text("host " + (config_.hostId.length() ? config_.hostId : String("not saved")), 12, 93, TFT_LIGHTGREY, 42);
  text(state_.hostStatus + (state_.hostStale(now) ? " stale" : " live") + "  rev " + String(state_.revision), 12, 116, TFT_LIGHTGREY, 40);
  text("sessions " + String(state_.sessionCount) + "  heap " + String(ESP.getFreeHeap()) +
    (frameBuffered_ ? " fb8" : " direct") + (state_.loadedFromCache ? " cache" : " MQTT"),
    12, 139, TFT_LIGHTGREY, 42);
  drawDeviceButton("联网", 12, deviceSelection_ == 0);
  drawDeviceButton("重启", 168, deviceSelection_ == 1);
}

void Ui::drawProtocolError() { text("Protocol incompatible", 54, 72, TFT_RED, 30); text(state_.protocolError, 40, 112, TFT_WHITE, 36); }

void Ui::drawAttention(uint32_t now) {
  if (now >= state_.attentionUntilMs) return;
  canvas_->fillRect(24, 78, 272, 76, TFT_RED);
  canvas_->setTextColor(TFT_WHITE, TFT_RED); canvas_->setCursor(42, 96); canvas_->print("ATTENTION");
  canvas_->setCursor(42, 122); canvas_->print(utf8Truncate(state_.attentionSessionId, 30));
}

void Ui::drawPageFooter() {
  if (state_.mode == ViewMode::DETAIL || state_.mode == ViewMode::RESET_CONFIRM || state_.mode == ViewMode::PROTOCOL_ERROR) return;
  ViewMode pages[] = {ViewMode::OVERVIEW, ViewMode::LIST, ViewMode::USAGE, ViewMode::PET, ViewMode::DIAGNOSTICS};
  canvas_->fillRect(0, kFooterY, 320, kFooterHeight, TFT_BLACK);
  for (uint8_t i = 0; i < 5; ++i) canvas_->fillCircle(126 + i * 17, kFooterDotsY, 3, state_.mode == pages[i] ? TFT_WHITE : TFT_DARKGREY);
  text("hold", 5, kFooterTextY, TFT_DARKGREY, 8); text("UP/DN pages", 225, kFooterTextY, TFT_DARKGREY, 12);
}

void Ui::draw(uint32_t now, bool wifi, bool mqtt) {
  canvas_->fillScreen(TFT_BLACK); drawHeader(now, wifi, mqtt);
  if (state_.mode == ViewMode::OVERVIEW) drawOverview(now);
  else if (state_.mode == ViewMode::LIST) drawList();
  else if (state_.mode == ViewMode::DETAIL) drawDetail();
  else if (state_.mode == ViewMode::USAGE) drawUsage();
  else if (state_.mode == ViewMode::PET) drawPet(now);
  else if (state_.mode == ViewMode::DIAGNOSTICS) drawDiagnostics(now, wifi, mqtt);
  else if (state_.mode == ViewMode::RESET_CONFIRM) drawReset();
  else drawProtocolError();
  drawPageFooter();
  drawAttention(now);
  if (frameBuffered_) frame_.pushSprite(0, 0);
}

void Ui::loop(uint32_t now, bool wifi, bool mqtt) {
  if (sleeping_) return;
  bool stale = state_.hostStale(now);
  bool attentionActive = now < state_.attentionUntilMs;
  if (stale != lastStale_) { state_.dirty = true; lastStale_ = stale; }
  if (wifi != lastWifi_ || mqtt != lastMqtt_) {
    state_.dirty = true; lastWifi_ = wifi; lastMqtt_ = mqtt;
  }
  if (attentionActive != lastAttentionActive_) {
    state_.dirty = true; lastAttentionActive_ = attentionActive;
  }
  bool animationDue = state_.mode == ViewMode::PET && now - lastFrameMs_ >= 500;
  if (state_.dirty || animationDue) {
    state_.dirty = false; lastFrameMs_ = now; draw(now, wifi, mqtt);
  }
}

UiCommand Ui::handleNavigation(int rawAction) {
  InputAction action = static_cast<InputAction>(rawAction);
  if (action == InputAction::NONE) return UiCommand::NONE;
  if (state_.mode == ViewMode::PROTOCOL_ERROR && action != InputAction::ENTER_RESET) return UiCommand::NONE;
  ViewMode pages[] = {ViewMode::OVERVIEW, ViewMode::LIST, ViewMode::USAGE, ViewMode::PET, ViewMode::DIAGNOSTICS};
  if (action == InputAction::PREV_PAGE || action == InputAction::NEXT_PAGE) {
    uint8_t index = 0;
    ViewMode current = state_.mode == ViewMode::DETAIL ? state_.detailReturnMode : state_.mode;
    for (uint8_t i = 0; i < 5; ++i) if (pages[i] == current) index = i;
    state_.mode = pages[(index + (action == InputAction::NEXT_PAGE ? 1 : 4)) % 5];
  } else if (action == InputAction::UP && state_.mode == ViewMode::LIST && state_.selected) --state_.selected;
  else if (action == InputAction::DOWN && state_.mode == ViewMode::LIST && state_.selected + 1 < state_.sessionCount) ++state_.selected;
  else if ((action == InputAction::UP || action == InputAction::DOWN) && state_.mode == ViewMode::DIAGNOSTICS) deviceSelection_ = 1 - deviceSelection_;
  else if (action == InputAction::OK) {
    if (state_.mode == ViewMode::DETAIL) state_.mode = state_.detailReturnMode;
    else if ((state_.mode == ViewMode::LIST || state_.mode == ViewMode::OVERVIEW) && state_.sessionCount) {
      state_.detailReturnMode = state_.mode; state_.mode = ViewMode::DETAIL;
    }
    else if (state_.mode == ViewMode::PET) state_.mode = ViewMode::DIAGNOSTICS;
    else if (state_.mode == ViewMode::DIAGNOSTICS) {
      state_.dirty = true;
      return deviceSelection_ == 0 ? UiCommand::CONNECT_WIFI : UiCommand::RESTART;
    }
  }
  else if (action == InputAction::TOGGLE_PET) state_.mode = state_.mode == ViewMode::PET ? ViewMode::LIST : ViewMode::PET;
  else if (action == InputAction::ENTER_RESET) { state_.resetReturnMode = state_.mode; state_.mode = ViewMode::RESET_CONFIRM; }
  else if (action == InputAction::CANCEL_RESET) state_.mode = state_.resetReturnMode;
  state_.dirty = true;
  return UiCommand::NONE;
}

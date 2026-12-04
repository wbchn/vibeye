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
constexpr uint16_t kPanelBackground = 0x1082;
constexpr uint16_t kHeaderBackground = 0x0843;
constexpr uint16_t kSelectedBackground = 0x1947;
constexpr uint16_t kSecondaryText = 0xB6FF;
constexpr uint16_t kMutedText = 0xCE59;
constexpr uint16_t kWorkingColor = 0x7FFF;
constexpr uint16_t kSuccessColor = 0x97F2;
constexpr uint16_t kWarningColor = 0xFFE0;
constexpr uint16_t kPermissionColor = 0xFD8C;
constexpr uint16_t kFailureColor = 0xFB2C;
constexpr uint16_t kAlertBackground = 0x6000;
constexpr int16_t kOverviewTableY = 112;
constexpr int16_t kOverviewTableHeight = 56;
constexpr int16_t kOverviewCountY = 138;
constexpr uint8_t kOverviewCountScale = 3;

String compactTokens(int64_t tokens) {
  if (tokens < 1000) return String(static_cast<long>(tokens));
  double divisor = tokens >= 1000000 ? 1000000.0 : 1000.0;
  String value(static_cast<double>(tokens) / divisor, 1);
  if (value.endsWith(".0")) value.remove(value.length() - 2);
  return value + (tokens >= 1000000 ? "M" : "K");
}

String compactDuration(int32_t milliseconds) {
  if (milliseconds < 1000) return String(milliseconds) + "ms";
  String value(static_cast<double>(milliseconds) / 1000.0, 1);
  if (value.endsWith(".0")) value.remove(value.length() - 2);
  return value + "s";
}
}

uint16_t Ui::statusColor(const String &status) const {
  if (status == "working") return kWorkingColor;
  if (status == "waiting_user") return kWarningColor;
  if (status == "waiting_permission") return kPermissionColor;
  if (status == "completed") return kSuccessColor;
  if (status == "failed") return kFailureColor;
  return kSecondaryText;
}

void Ui::begin() {
  pinMode(VIBEYE_TFT_BL, OUTPUT);
  digitalWrite(VIBEYE_TFT_BL, VIBEYE_TFT_BACKLIGHT_ACTIVE_HIGH ? HIGH : LOW);
  tft_.init(); tft_.setRotation(VIBEYE_TFT_ROTATION);
  tft_.writecommand(TFT_MADCTL);
  tft_.writedata(TFT_MAD_MX | TFT_MAD_MY | TFT_MAD_MV | TFT_MAD_COLOR_ORDER);
  tft_.fillScreen(TFT_BLACK);
  Serial.printf("display: direct rendering free_heap=%u\n", ESP.getFreeHeap());
  font_.begin(tft_);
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
  brightness_ = constrain(value, 20, 255);
  analogWrite(VIBEYE_TFT_BL, VIBEYE_TFT_BACKLIGHT_ACTIVE_HIGH ? brightness_ : 255 - brightness_);
}

void Ui::showProvisioning(bool started) {
  if (started) {
    deviceMessage_ = "";
    state_.mode = ViewMode::PROVISIONING;
  } else {
    deviceMessage_ = "AP start failed";
    state_.mode = ViewMode::DIAGNOSTICS;
  }
  state_.dirty = true;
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

void Ui::textClipped(const String &value, int16_t x, int16_t y, int16_t maxWidth,
                     uint16_t color, uint8_t maxPoints, uint16_t background) {
  String safe = utf8Truncate(value, maxPoints);
  String rendered;
  String ellipsis = font_.getUTF8Width("…") > 0 ? String("…") : String("~");
  for (size_t i = 0; i < safe.length();) {
    uint8_t lead = static_cast<uint8_t>(safe[i]);
    size_t width = lead < 0x80 ? 1 : (lead & 0xE0) == 0xC0 ? 2 : (lead & 0xF0) == 0xE0 ? 3 : 4;
    String glyph = safe.substring(i, min(i + width, safe.length()));
    String resolved = font_.getUTF8Width(glyph.c_str()) > 0 ? glyph : String("?");
    if (font_.getUTF8Width((rendered + resolved).c_str()) > maxWidth) {
      while (rendered.length() && font_.getUTF8Width((rendered + ellipsis).c_str()) > maxWidth) {
        size_t cut = rendered.length() - 1;
        while (cut && (static_cast<uint8_t>(rendered[cut]) & 0xC0) == 0x80) --cut;
        rendered.remove(cut);
      }
      if (font_.getUTF8Width((rendered + ellipsis).c_str()) <= maxWidth) rendered += ellipsis;
      break;
    }
    rendered += resolved;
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

void Ui::textCentered(const String &value, int16_t center, int16_t y, uint16_t color,
                      uint8_t maxPoints, uint16_t background) {
  String safe = utf8Truncate(value, maxPoints);
  int16_t x = center - font_.getUTF8Width(safe.c_str()) / 2;
  text(safe, x, y, color, maxPoints, background);
}

void Ui::textWrapped(const String &value, int16_t x, int16_t y, int16_t maxWidth,
                     uint16_t color, uint8_t maxPoints, uint16_t background) {
  String safe = utf8Truncate(value, maxPoints);
  size_t position = 0;
  for (uint8_t lineIndex = 0; lineIndex < 2 && position < safe.length(); ++lineIndex) {
    size_t lineStart = position;
    size_t breakInput = 0;
    String breakRendered;
    String line;
    bool overflow = false;
    while (position < safe.length()) {
      uint8_t lead = static_cast<uint8_t>(safe[position]);
      size_t width = lead < 0x80 ? 1 : (lead & 0xE0) == 0xC0 ? 2 : (lead & 0xF0) == 0xE0 ? 3 : 4;
      String glyph = safe.substring(position, min(position + width, safe.length()));
      String resolved = font_.getUTF8Width(glyph.c_str()) > 0 ? glyph : String("?");
      if (font_.getUTF8Width((line + resolved).c_str()) > maxWidth) {
        overflow = true;
        if (lineIndex == 0 && breakInput > lineStart) {
          line = breakRendered;
          position = breakInput;
          while (position < safe.length() && safe[position] == ' ') ++position;
        }
        break;
      }
      line += resolved;
      position += width;
      if (glyph == " ") {
        breakInput = position;
        breakRendered = line;
        breakRendered.trim();
      }
    }
    line.trim();
    if (lineIndex == 1 && (overflow || position < safe.length())) {
      String ellipsis = font_.getUTF8Width("…") > 0 ? String("…") : String("~");
      while (line.length() && font_.getUTF8Width((line + ellipsis).c_str()) > maxWidth) {
        size_t cut = line.length() - 1;
        while (cut && (static_cast<uint8_t>(line[cut]) & 0xC0) == 0x80) --cut;
        line.remove(cut);
      }
      if (font_.getUTF8Width((line + ellipsis).c_str()) <= maxWidth) line += ellipsis;
    }
    font_.setForegroundColor(color); font_.setBackgroundColor(background);
    font_.setCursor(x, y + lineIndex * 16 + 12); font_.print(line);
  }
}

void Ui::drawHeader(uint32_t now, bool wifi, bool mqtt, bool full) {
  const char *page = state_.mode == ViewMode::OVERVIEW ? "OVERVIEW" : state_.mode == ViewMode::LIST ? "TASKS" :
    state_.mode == ViewMode::DETAIL ? "DETAIL" : state_.mode == ViewMode::USAGE ? "USAGE" :
    state_.mode == ViewMode::PET ? "PET" : state_.mode == ViewMode::DIAGNOSTICS ? "DEVICE" :
    state_.mode == ViewMode::PROVISIONING ? "SETUP" : "VIBEYE";
  if (full) {
    tft_.fillRect(0, 0, 320, kHeaderHeight, kHeaderBackground);
    tft_.setTextColor(TFT_WHITE, kHeaderBackground); tft_.setCursor(5, kHeaderTextY); tft_.print(page);
  } else {
    tft_.fillRect(88, 0, 36, kHeaderHeight, kHeaderBackground);
    tft_.fillRect(210, 0, 110, kHeaderHeight, kHeaderBackground);
  }
  tft_.setTextColor(wifi ? kSuccessColor : kFailureColor, kHeaderBackground); tft_.setCursor(92, kHeaderTextY); tft_.print(wifi ? "W" : "-");
  tft_.setTextColor(mqtt ? kSuccessColor : kFailureColor, kHeaderBackground); tft_.setCursor(108, kHeaderTextY); tft_.print(mqtt ? "M" : "-");
  bool stale = state_.hostStale(now) || state_.hostStatus != "online";
  const char *connection = !wifi ? "WIFI DOWN" : !mqtt ? "MQTT DOWN" : stale ? "HOST STALE" : "HOST LIVE";
  bool healthy = wifi && mqtt && !stale;
  tft_.setTextColor(healthy ? kSuccessColor : kWarningColor, kHeaderBackground); tft_.setCursor(216, kHeaderTextY); tft_.print(connection);
}

void Ui::drawProgress(const String &label, int16_t value, int16_t y, uint16_t color) {
  text(label, 14, y, kSecondaryText, 18);
  tft_.drawRect(118, y + 1, 150, 12, kMutedText);
  tft_.fillRect(120, y + 3, 146, 8, TFT_BLACK);
  if (value >= 0) tft_.fillRect(120, y + 3, constrain(value, 0, 100) * 146 / 100, 8, color);
  tft_.fillRect(270, y, 48, 16, TFT_BLACK);
  text(value < 0 ? "N/A" : String(value) + "%", 274, y, value < 0 ? kMutedText : TFT_WHITE, 5);
}

void Ui::drawOverview(uint32_t now) {
  tft_.fillRect(0, kOverviewTableY + kOverviewTableHeight, 320,
                kFooterY - kOverviewTableY - kOverviewTableHeight, TFT_BLACK);
  bool offline = state_.hostStale(now) || state_.hostStatus != "online";
  const uint16_t panel = kPanelBackground;
  uint16_t accent = offline ? kMutedText : (state_.sessionCount ? statusColor(state_.sessions[0].status) : kSecondaryText);
  tft_.fillRoundRect(8, 22, 304, 82, 7, panel);
  tft_.drawRoundRect(8, 22, 304, 82, 7, accent);
  if (state_.sessionCount) {
    UiSession &s = state_.sessions[0];
    text(s.status, 18, 27, accent, 22, panel);
    textRight(s.provider, 302, 168, 27, kSecondaryText, 16, panel);
    textWrapped(s.title.length() ? s.title : s.id, 18, 54, 284, TFT_WHITE, 48, panel);
  } else text(offline ? "Host offline / cached" : "No active sessions", 18, 57, TFT_WHITE, 38, panel);
  const char *states[] = {"AUTH", "USER", "FAIL", "RUN", "DONE", "IDLE"};
  const char *values[] = {"waiting_permission", "waiting_user", "failed", "working", "completed", "idle"};
  const uint16_t table = kPanelBackground, divider = 0x528A;
  tft_.fillRoundRect(10, kOverviewTableY, 300, kOverviewTableHeight, 4, table);
  tft_.drawFastHLine(10, 131, 300, divider);
  for (uint8_t i = 1; i < 6; ++i) tft_.drawFastVLine(10 + i * 50, kOverviewTableY, kOverviewTableHeight, divider);
  for (uint8_t i = 0; i < 6; ++i) {
    uint8_t count = 0; for (uint8_t j = 0; j < state_.sessionCount; ++j) if (state_.sessions[j].status == values[i]) ++count;
    int16_t center = 35 + i * 50;
    textCentered(states[i], center, 115, kSecondaryText, 6, table);
    tft_.setTextFont(1);
    tft_.setTextSize(kOverviewCountScale);
    tft_.setTextColor(statusColor(values[i]), table);
    String number(count);
    tft_.setCursor(center - tft_.textWidth(number) / 2, kOverviewCountY);
    tft_.print(number);
    tft_.setTextSize(1);
  }
  if (state_.usage.fiveHour.usedPct >= 0) {
    drawProgress("5 hour", state_.usage.fiveHour.usedPct, 177, kWorkingColor);
  } else if (state_.usage.dailyTokens >= 0) {
    text("TODAY TOKENS", 14, 177, TFT_LIGHTGREY, 18);
    textRight(compactTokens(state_.usage.dailyTokens), 302, 220, 177, kWorkingColor, 12);
  }
  if (state_.sessionCount) {
    tft_.drawFastHLine(10, 197, 300, divider);
    UiSession &s = state_.sessions[0];
    textClipped("PROJECT " + (s.project.length() ? s.project : String("-")), 14, 204, 145,
                TFT_LIGHTGREY, 32);
    text(String("CTX ") + (s.contextPct >= 0 ? String(s.contextPct) + "%" : String("-")),
         164, 204, TFT_LIGHTGREY, 10);
    textRight(String("TASK ") + (s.tokens >= 0 ? compactTokens(s.tokens) : String("-")),
              302, 224, 204, TFT_LIGHTGREY, 14);
  }
}

void Ui::drawList() {
  for (uint8_t i = 0; i < VIBEYE_MAX_SESSIONS; ++i) {
    int y = 18 + i * 34;
    uint16_t bg = i == state_.selected ? kSelectedBackground : (i % 2 ? kPanelBackground : TFT_BLACK);
    tft_.fillRect(0, y, 320, 33, bg);
    if (i >= state_.sessionCount) continue;
    if (i == state_.selected) tft_.drawRect(0, y, 320, 33, kSecondaryText);
    UiSession &s = state_.sessions[i];
    tft_.fillCircle(8, y + 10, 5, statusColor(s.status));
    text(s.title.length() ? s.title : s.id, 18, y + 1, TFT_WHITE, 34, bg);
    String metrics;
    if (s.tokens >= 0) metrics = compactTokens(s.tokens) + " tok";
    if (s.ttftMs >= 0) {
      if (metrics.length()) metrics += "  ";
      metrics += "TTFT " + compactDuration(s.ttftMs);
    }
    textClipped(s.provider + "  " + s.activity, 18, y + 16,
                metrics.length() ? 145 : 292, kSecondaryText, 42, bg);
    if (metrics.length()) textRight(metrics, 312, 166, y + 16, TFT_LIGHTGREY, 24, bg);
  }
}

void Ui::drawDetail() {
  const int16_t rows[] = {30, 56, 82, 108, 134, 158, 182};
  for (int16_t y : rows) tft_.fillRect(0, y, 320, 18, TFT_BLACK);
  if (!state_.sessionCount) { text("No sessions", 12, 50, TFT_LIGHTGREY, 32); return; }
  UiSession &s = state_.sessions[state_.selected];
  text(s.title, 12, 30, TFT_WHITE, 48); text(s.provider + " / " + s.status, 12, 56, statusColor(s.status), 40);
  text(s.project, 12, 82, TFT_LIGHTGREY, 24); text(s.activity, 12, 108, TFT_LIGHTGREY, 32);
  text("tokens " + String(s.tokens < 0 ? "N/A" : String(s.tokens)) + "  context " + (s.contextPct < 0 ? String("N/A") : String(s.contextPct) + "%"), 12, 134, TFT_LIGHTGREY, 38);
  text("TTFT " + (s.ttftMs < 0 ? String("N/A") : compactDuration(s.ttftMs)), 12, 158, TFT_LIGHTGREY, 24);
  text(s.observedAt, 12, 182, TFT_LIGHTGREY, 36); text("OK back", 12, kFooterTextY, kMutedText, 20);
}

void Ui::drawUsage() {
  const uint16_t panel = kPanelBackground;
  tft_.fillRoundRect(10, 24, 300, 54, 5, panel);
  text("TODAY TOKENS", 18, 31, kSecondaryText, 18, panel);
  textRight(state_.usage.dailyTokens >= 0 ? compactTokens(state_.usage.dailyTokens) + " tok" : String("N/A"),
            300, 170, 31, state_.usage.dailyTokens >= 0 ? kWorkingColor : kMutedText, 18, panel);
  text(state_.usage.dailyDate.length() ? state_.usage.dailyDate : String("date unavailable"),
       18, 54, kMutedText, 24, panel);

  text("CODEX QUOTA", 14, 91, TFT_WHITE, 20);
  tft_.fillRect(176, 87, 134, 19, TFT_BLACK);
  textRight(state_.usage.state, 302, 180, 91,
            state_.usage.state == "available" ? kSuccessColor : kWarningColor, 16);
  drawProgress("5 hour", state_.usage.fiveHour.usedPct, 116, kWorkingColor);
  tft_.fillRect(10, 135, 300, 17, TFT_BLACK);
  text(state_.usage.fiveHour.resetsAt.length() ? "reset " + state_.usage.fiveHour.resetsAt : "reset unavailable",
       14, 136, TFT_LIGHTGREY, 40);
  drawProgress("7 day", state_.usage.weekly.usedPct, 165, kSecondaryText);
  tft_.fillRect(10, 184, 300, 17, TFT_BLACK);
  text(state_.usage.weekly.resetsAt.length() ? "reset " + state_.usage.weekly.resetsAt : "reset unavailable",
       14, 185, TFT_LIGHTGREY, 40);
}

void Ui::drawPet(uint32_t now) {
  tft_.fillRect(0, kHeaderHeight, 320, kFooterY - kHeaderHeight, TFT_BLACK);
  bool offline = state_.hostStale(now) || state_.hostStatus != "online";
  String status = offline || !state_.sessionCount ? "offline" : state_.sessions[0].status;
  uint16_t color = offline ? kMutedText : statusColor(status);
  bool frame = (now / 500) % 2;
  tft_.fillCircle(160, 120, 62, color); tft_.drawCircle(160, 120, 62, TFT_WHITE);
  tft_.fillCircle(138, 104, 7, TFT_BLACK); tft_.fillCircle(182, 104, 7, TFT_BLACK);
  bool celebrating = status == "completed" && now - state_.lastSnapshotMs < 5000;
  if (celebrating) { tft_.fillCircle(128, 76, 8, TFT_YELLOW); tft_.fillCircle(198, 70, 6, TFT_YELLOW); }
  if (status == "failed" || status == "waiting_permission") tft_.drawLine(140, 148, 180, 136, TFT_BLACK);
  else if (offline) { tft_.drawFastHLine(140, 142, 40, TFT_BLACK); text("z z", 210, 66, TFT_LIGHTGREY, 5); }
  else tft_.drawLine(140, 136, 160, 148, TFT_BLACK), tft_.drawLine(160, 148, 180, 136, TFT_BLACK);
  if (!offline && status == "working") {
    tft_.drawLine(98, 120, frame ? 78 : 88, frame ? 92 : 148, kWorkingColor);
    tft_.drawLine(222, 120, frame ? 242 : 232, frame ? 148 : 92, kWorkingColor);
  } else if (!offline && status == "waiting_user") {
    tft_.drawCircle(252, 92, frame ? 12 : 8, TFT_YELLOW); tft_.drawCircle(252, 92, frame ? 20 : 15, TFT_YELLOW);
  } else if (!offline && status == "waiting_permission") {
    text("!", 154, 34, frame ? TFT_WHITE : kPermissionColor, 1);
  }
  text(offline ? "offline / sleeping" : status, 104, 201, TFT_WHITE, 24);
  lastPetOffline_ = offline;
  lastPetStatus_ = status;
  drawnCelebrating_ = celebrating;
}

void Ui::drawPetAnimation(uint32_t now) {
  bool offline = state_.hostStale(now) || state_.hostStatus != "online";
  if (offline || !state_.sessionCount) return;
  String status = state_.sessions[0].status;
  bool frame = (now / 500) % 2;
  if (status == "working") {
    tft_.fillRect(70, 84, 28, 73, TFT_BLACK);
    tft_.fillRect(223, 84, 28, 73, TFT_BLACK);
    tft_.drawLine(98, 120, frame ? 78 : 88, frame ? 92 : 148, kWorkingColor);
    tft_.drawLine(222, 120, frame ? 242 : 232, frame ? 148 : 92, kWorkingColor);
  } else if (status == "waiting_user") {
    tft_.fillRect(228, 66, 49, 49, TFT_BLACK);
    tft_.drawCircle(252, 92, frame ? 12 : 8, TFT_YELLOW);
    tft_.drawCircle(252, 92, frame ? 20 : 15, TFT_YELLOW);
  } else if (status == "waiting_permission") {
    tft_.fillRect(148, 30, 24, 24, TFT_BLACK);
    text("!", 154, 34, frame ? TFT_WHITE : kPermissionColor, 1);
  }
}

void Ui::drawReset() {
  text("Clear network configuration?", 40, 72, TFT_YELLOW, 34);
  text("OK confirm", 92, 120, kFailureColor, 20); text("UP/DOWN cancel", 82, 154, TFT_LIGHTGREY, 24);
}

void Ui::drawDeviceButton(const String &label, int16_t x, int16_t width, bool selected) {
  uint16_t background = selected ? kSelectedBackground : kPanelBackground;
  tft_.fillRoundRect(x, 184, width, 30, 5, background);
  if (selected) tft_.drawRoundRect(x, 184, width, 30, 5, kWorkingColor);
  textCentered(label, x + width / 2, 192, selected ? TFT_WHITE : kSecondaryText, 8, background);
}

void Ui::drawDiagnostics(uint32_t now, bool wifi, bool mqtt) {
  const int16_t rows[] = {24, 47, 70, 93, 116, 139, 163};
  for (int16_t y : rows) tft_.fillRect(0, y, 320, 18, TFT_BLACK);
  tft_.fillRect(0, 181, 320, 43, TFT_BLACK);
  String ssid = config_.wifiSsid.length() ? config_.wifiSsid : "not saved";
  text("WiFi " + ssid, 12, 24, TFT_WHITE, 38);
  text(String("network ") + (wifi ? "connected" : "disconnected"), 12, 47, wifi ? kSuccessColor : kWarningColor, 34);
  text(String("MQTT ") + (mqtt ? "connected" : "disconnected"), 12, 70, mqtt ? kSuccessColor : kWarningColor, 34);
  text("host " + (config_.hostId.length() ? config_.hostId : String("not saved")), 12, 93, TFT_LIGHTGREY, 42);
  text(state_.hostStatus + (state_.hostStale(now) ? " stale" : " live") + "  rev " + String(state_.revision), 12, 116, TFT_LIGHTGREY, 40);
  text("sessions " + String(state_.sessionCount) + "  heap " + String(ESP.getFreeHeap()) +
    " direct" + (state_.loadedFromCache ? " cache" : " MQTT"),
    12, 139, TFT_LIGHTGREY, 42);
  int16_t brightnessPct = (static_cast<int32_t>(brightness_) * 100 + 127) / 255;
  if (brightnessEditing_) {
    drawProgress("brightness", brightnessPct, 163, kWarningColor);
    text("UP + / DOWN -   OK save", 12, 188, TFT_WHITE, 28);
    text("hold OK cancel", 212, 205, kMutedText, 16);
    return;
  }
  if (deviceMessage_.length()) text(deviceMessage_, 12, 163, kFailureColor, 32);
  else text("brightness " + String(brightnessPct) + "%", 12, 163, TFT_LIGHTGREY, 24);
  drawDeviceButton("配网", 8, 94, deviceSelection_ == 0);
  drawDeviceButton("亮度", 113, 94, deviceSelection_ == 1);
  drawDeviceButton("重启", 218, 94, deviceSelection_ == 2);
}

void Ui::drawProvisioning() {
  String suffix = config_.deviceId.substring(config_.deviceId.length() > 6 ? config_.deviceId.length() - 6 : 0);
  String apName = String(VIBEYE_PROVISION_AP_PREFIX) + suffix;
  text("Configuration portal active", 30, 42, kSuccessColor, 36);
  text("Connect Wi-Fi", 20, 78, TFT_LIGHTGREY, 24);
  textCentered(apName, 160, 102, TFT_WHITE, 32);
  text("Then open", 20, 138, TFT_LIGHTGREY, 20);
  textCentered("http://192.168.4.1", 160, 164, kWorkingColor, 32);
  text("Save settings to restart", 64, 201, kMutedText, 32);
}

void Ui::drawProtocolError() { text("Protocol incompatible", 54, 72, kFailureColor, 30); text(state_.protocolError, 40, 112, TFT_WHITE, 36); }

void Ui::drawAttention(uint32_t now) {
  if (now >= state_.attentionUntilMs) return;
  tft_.fillRect(24, 78, 272, 76, kAlertBackground);
  tft_.drawRect(24, 78, 272, 76, kFailureColor);
  tft_.setTextColor(TFT_WHITE, kAlertBackground); tft_.setCursor(42, 96); tft_.print("ATTENTION");
  tft_.setCursor(42, 122); tft_.print(utf8Truncate(state_.attentionSessionId, 30));
}

void Ui::drawPageFooter() {
  tft_.fillRect(0, kFooterY, 320, kFooterHeight, TFT_BLACK);
  if (brightnessEditing_ || state_.mode == ViewMode::DETAIL || state_.mode == ViewMode::PROVISIONING ||
      state_.mode == ViewMode::RESET_CONFIRM || state_.mode == ViewMode::PROTOCOL_ERROR) return;
  ViewMode pages[] = {ViewMode::OVERVIEW, ViewMode::LIST, ViewMode::USAGE, ViewMode::PET, ViewMode::DIAGNOSTICS};
  for (uint8_t i = 0; i < 5; ++i) tft_.fillCircle(126 + i * 17, kFooterDotsY, 3, state_.mode == pages[i] ? TFT_WHITE : TFT_DARKGREY);
  text("hold", 5, kFooterTextY, kMutedText, 8); text("UP/DN pages", 225, kFooterTextY, kMutedText, 12);
}

void Ui::draw(uint32_t now, bool wifi, bool mqtt) {
  bool pageChanged = !hasDrawn_ || state_.mode != lastDrawnMode_;
  bool editChanged = brightnessEditing_ != lastBrightnessEditing_;
  bool clearBody = pageChanged || forceClear_;
  if (clearBody) tft_.fillRect(0, kHeaderHeight, 320, 240 - kHeaderHeight, TFT_BLACK);
  drawHeader(now, wifi, mqtt, pageChanged);
  if (state_.mode == ViewMode::OVERVIEW) drawOverview(now);
  else if (state_.mode == ViewMode::LIST) drawList();
  else if (state_.mode == ViewMode::DETAIL) drawDetail();
  else if (state_.mode == ViewMode::USAGE) drawUsage();
  else if (state_.mode == ViewMode::PET) {
    bool offline = state_.hostStale(now) || state_.hostStatus != "online";
    String status = offline || !state_.sessionCount ? "offline" : state_.sessions[0].status;
    bool celebrating = status == "completed" && now - state_.lastSnapshotMs < 5000;
    if (clearBody || offline != lastPetOffline_ || status != lastPetStatus_ || celebrating != drawnCelebrating_) {
      drawPet(now);
    }
  }
  else if (state_.mode == ViewMode::DIAGNOSTICS) drawDiagnostics(now, wifi, mqtt);
  else if (state_.mode == ViewMode::PROVISIONING) drawProvisioning();
  else if (state_.mode == ViewMode::RESET_CONFIRM) drawReset();
  else drawProtocolError();
  if (clearBody || editChanged) drawPageFooter();
  drawAttention(now);
  hasDrawn_ = true;
  forceClear_ = false;
  lastDrawnMode_ = state_.mode;
  lastBrightnessEditing_ = brightnessEditing_;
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
    state_.dirty = true; forceClear_ = true; lastAttentionActive_ = attentionActive;
  }
  bool celebrating = state_.mode == ViewMode::PET && state_.sessionCount &&
    state_.sessions[0].status == "completed" && now - state_.lastSnapshotMs < 5000;
  if (celebrating != lastCelebrating_) {
    state_.dirty = true;
    lastCelebrating_ = celebrating;
  }
  bool petAnimated = state_.mode == ViewMode::PET && state_.sessionCount &&
    (state_.sessions[0].status == "working" || state_.sessions[0].status == "waiting_user" ||
     state_.sessions[0].status == "waiting_permission");
  bool animationDue = petAnimated && now - lastFrameMs_ >= 500;
  if (state_.dirty) {
    state_.dirty = false; lastFrameMs_ = now; draw(now, wifi, mqtt);
  } else if (animationDue) {
    lastFrameMs_ = now;
    drawPetAnimation(now);
  }
}

UiCommand Ui::handleNavigation(int rawAction) {
  InputAction action = static_cast<InputAction>(rawAction);
  if (action == InputAction::NONE) return UiCommand::NONE;
  if (state_.mode == ViewMode::PROVISIONING) return UiCommand::NONE;
  if (state_.mode == ViewMode::PROTOCOL_ERROR && action != InputAction::ENTER_RESET) return UiCommand::NONE;

  if (brightnessEditing_) {
    if (action == InputAction::UP || action == InputAction::PREV_PAGE) {
      setBrightness(brightness_ < 246 ? brightness_ + 10 : 255);
    } else if (action == InputAction::DOWN || action == InputAction::NEXT_PAGE) {
      setBrightness(brightness_ > 29 ? brightness_ - 10 : 20);
    } else if (action == InputAction::OK) {
      brightnessEditing_ = false;
      state_.dirty = true;
      return UiCommand::SAVE_BRIGHTNESS;
    } else if (action == InputAction::TOGGLE_PET) {
      setBrightness(brightnessOriginal_);
      brightnessEditing_ = false;
    } else if (action == InputAction::ENTER_RESET) {
      setBrightness(brightnessOriginal_);
      brightnessEditing_ = false;
      state_.resetReturnMode = state_.mode;
      state_.mode = ViewMode::RESET_CONFIRM;
    }
    state_.dirty = true;
    return UiCommand::NONE;
  }

  ViewMode pages[] = {ViewMode::OVERVIEW, ViewMode::LIST, ViewMode::USAGE, ViewMode::PET, ViewMode::DIAGNOSTICS};
  if (action == InputAction::PREV_PAGE || action == InputAction::NEXT_PAGE) {
    uint8_t index = 0;
    ViewMode current = state_.mode == ViewMode::DETAIL ? state_.detailReturnMode : state_.mode;
    for (uint8_t i = 0; i < 5; ++i) if (pages[i] == current) index = i;
    state_.mode = pages[(index + (action == InputAction::NEXT_PAGE ? 1 : 4)) % 5];
  } else if (action == InputAction::UP && state_.mode == ViewMode::LIST && state_.selected) --state_.selected;
  else if (action == InputAction::DOWN && state_.mode == ViewMode::LIST && state_.selected + 1 < state_.sessionCount) ++state_.selected;
  else if (action == InputAction::UP && state_.mode == ViewMode::DIAGNOSTICS) deviceSelection_ = (deviceSelection_ + 2) % 3;
  else if (action == InputAction::DOWN && state_.mode == ViewMode::DIAGNOSTICS) deviceSelection_ = (deviceSelection_ + 1) % 3;
  else if (action == InputAction::OK) {
    if (state_.mode == ViewMode::DETAIL) state_.mode = state_.detailReturnMode;
    else if ((state_.mode == ViewMode::LIST || state_.mode == ViewMode::OVERVIEW) && state_.sessionCount) {
      state_.detailReturnMode = state_.mode; state_.mode = ViewMode::DETAIL;
    }
    else if (state_.mode == ViewMode::PET) state_.mode = ViewMode::DIAGNOSTICS;
    else if (state_.mode == ViewMode::DIAGNOSTICS) {
      state_.dirty = true;
      if (deviceSelection_ == 0) return UiCommand::START_PROVISIONING;
      if (deviceSelection_ == 2) return UiCommand::RESTART;
      brightnessOriginal_ = brightness_;
      brightnessEditing_ = true;
    }
  }
  else if (action == InputAction::TOGGLE_PET) state_.mode = state_.mode == ViewMode::PET ? ViewMode::LIST : ViewMode::PET;
  else if (action == InputAction::ENTER_RESET) { state_.resetReturnMode = state_.mode; state_.mode = ViewMode::RESET_CONFIRM; }
  else if (action == InputAction::CANCEL_RESET) state_.mode = state_.resetReturnMode;
  state_.dirty = true;
  return UiCommand::NONE;
}

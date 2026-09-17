#pragma once
#include <TFT_eSPI.h>
#include <U8g2_for_TFT_eSPI.h>
#include "device_state.h"

class Ui {
 public:
  explicit Ui(DeviceState &state) : state_(state) {}
  void begin();
  void setBrightness(uint8_t value);
  void setSleeping(bool sleeping);
  void loop(uint32_t now, bool wifi, bool mqtt);
  void handleNavigation(int action);

 private:
  void draw(uint32_t now, bool wifi, bool mqtt);
  void drawHeader(uint32_t now, bool wifi, bool mqtt);
  void drawOverview(uint32_t now);
  void drawList();
  void drawDetail();
  void drawUsage();
  void drawPet(uint32_t now);
  void drawReset();
  void drawDiagnostics(uint32_t now);
  void drawProtocolError();
  void drawAttention();
  void drawPageFooter();
  void drawProgress(const String &label, int16_t value, int16_t y, uint16_t color);
  void text(const String &value, int16_t x, int16_t y, uint16_t color, uint8_t maxPoints, uint16_t background = TFT_BLACK);
  uint16_t statusColor(const String &status) const;
  DeviceState &state_;
  TFT_eSPI tft_;
  U8g2_for_TFT_eSPI font_;
  uint32_t lastFrameMs_ = 0;
  bool lastStale_ = true;
  uint8_t brightness_ = 220;
  bool sleeping_ = false;
};

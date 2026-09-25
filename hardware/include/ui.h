#pragma once
#include <TFT_eSPI.h>
#include <U8g2_for_TFT_eSPI.h>
#include "device_state.h"

enum class UiCommand : uint8_t { NONE, CONNECT_WIFI, RESTART };

class Ui {
 public:
  Ui(DeviceState &state, const DeviceConfig &config)
    : state_(state), config_(config), frame_(&tft_) {}
  void begin();
  void setBrightness(uint8_t value);
  void setSleeping(bool sleeping);
  void loop(uint32_t now, bool wifi, bool mqtt);
  UiCommand handleNavigation(int action);

 private:
  void draw(uint32_t now, bool wifi, bool mqtt);
  void drawHeader(uint32_t now, bool wifi, bool mqtt);
  void drawOverview(uint32_t now);
  void drawList();
  void drawDetail();
  void drawUsage();
  void drawPet(uint32_t now);
  void drawReset();
  void drawDiagnostics(uint32_t now, bool wifi, bool mqtt);
  void drawDeviceButton(const String &label, int16_t x, bool selected);
  void drawProtocolError();
  void drawAttention(uint32_t now);
  void drawPageFooter();
  void drawProgress(const String &label, int16_t value, int16_t y, uint16_t color);
  void text(const String &value, int16_t x, int16_t y, uint16_t color, uint8_t maxPoints, uint16_t background = TFT_BLACK);
  void textRight(const String &value, int16_t right, int16_t left, int16_t y,
                 uint16_t color, uint8_t maxPoints, uint16_t background = TFT_BLACK);
  uint16_t statusColor(const String &status) const;
  DeviceState &state_;
  const DeviceConfig &config_;
  TFT_eSPI tft_;
  TFT_eSprite frame_;
  TFT_eSPI *canvas_ = &tft_;
  U8g2_for_TFT_eSPI font_;
  uint32_t lastFrameMs_ = 0;
  bool lastStale_ = true;
  bool lastWifi_ = false;
  bool lastMqtt_ = false;
  bool lastAttentionActive_ = false;
  bool frameBuffered_ = false;
  uint8_t deviceSelection_ = 0;
  uint8_t brightness_ = 220;
  bool sleeping_ = false;
};

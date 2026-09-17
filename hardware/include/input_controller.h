#pragma once
#include <Arduino.h>

enum class InputAction : uint8_t { NONE, UP, DOWN, OK, PREV_PAGE, NEXT_PAGE, TOGGLE_PET, ENTER_RESET, CANCEL_RESET, CONFIRM_RESET };

class InputController {
 public:
  void begin();
  InputAction poll(uint32_t now, bool resetPage);

 private:
  bool stablePressed(uint8_t pin, uint8_t index, uint32_t now);
  bool raw_[3]{false, false, false};
  bool stable_[3]{false, false, false};
  uint32_t changedAt_[3]{0, 0, 0};
  uint32_t okStarted_ = 0;
  uint32_t upStarted_ = 0;
  uint32_t downStarted_ = 0;
  uint32_t chordStarted_ = 0;
  bool longSent_ = false;
  bool upLongSent_ = false;
  bool downLongSent_ = false;
  bool chordSent_ = false;
};

#include "board_pins.h"
#include "input_controller.h"

static constexpr uint32_t DEBOUNCE_MS = 35;
static constexpr uint32_t LONG_OK_MS = 1500;
static constexpr uint32_t PAGE_HOLD_MS = 800;
static constexpr uint32_t RESET_CHORD_MS = 8000;

void InputController::begin() {
  pinMode(UP_BUTTON_PIN, INPUT_PULLUP);
  pinMode(OK_BUTTON_PIN, INPUT_PULLUP);
  pinMode(DOWN_BUTTON_PIN, INPUT_PULLUP);
}

bool InputController::stablePressed(uint8_t pin, uint8_t index, uint32_t now) {
  bool next = digitalRead(pin) == LOW;
  if (next != raw_[index]) { raw_[index] = next; changedAt_[index] = now; }
  if (now - changedAt_[index] >= DEBOUNCE_MS) stable_[index] = raw_[index];
  return stable_[index];
}

InputAction InputController::poll(uint32_t now, bool resetPage) {
  bool wasUp = stable_[0], wasOk = stable_[1], wasDown = stable_[2];
  bool up = stablePressed(UP_BUTTON_PIN, 0, now);
  bool ok = stablePressed(OK_BUTTON_PIN, 1, now);
  bool down = stablePressed(DOWN_BUTTON_PIN, 2, now);
  if (up && down) {
    upLongSent_ = true; downLongSent_ = true;
    if (!chordStarted_) chordStarted_ = now;
    if (!chordSent_ && now - chordStarted_ >= RESET_CHORD_MS) {
      chordSent_ = true; return InputAction::ENTER_RESET;
    }
  } else {
    bool completedChord = chordSent_;
    chordStarted_ = 0; chordSent_ = false;
    if (completedChord) return InputAction::NONE;
  }
  if (up && !wasUp) { upStarted_ = now; upLongSent_ = false; }
  if (down && !wasDown) { downStarted_ = now; downLongSent_ = false; }
  if (!resetPage && up && !down && !upLongSent_ && now - upStarted_ >= PAGE_HOLD_MS) {
    upLongSent_ = true; return InputAction::PREV_PAGE;
  }
  if (!resetPage && down && !up && !downLongSent_ && now - downStarted_ >= PAGE_HOLD_MS) {
    downLongSent_ = true; return InputAction::NEXT_PAGE;
  }
  if (!up && wasUp) {
    if (resetPage) return InputAction::CANCEL_RESET;
    if (!upLongSent_) return InputAction::UP;
  }
  if (!down && wasDown) {
    if (resetPage) return InputAction::CANCEL_RESET;
    if (!downLongSent_) return InputAction::DOWN;
  }
  if (up || down) return InputAction::NONE;
  if (ok && !wasOk) { okStarted_ = now; longSent_ = false; }
  if (ok && !longSent_ && now - okStarted_ >= LONG_OK_MS) {
    longSent_ = true; return InputAction::TOGGLE_PET;
  }
  if (!ok && wasOk && !longSent_) return resetPage ? InputAction::CONFIRM_RESET : InputAction::OK;
  return InputAction::NONE;
}

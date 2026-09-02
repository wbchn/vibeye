#pragma once

// ESP32-C3 SuperMini + ST7789 SPI defaults. The UI is landscape (320x240).
// Confirm the silkscreen/module wiring before powering the display.
#define VIBEYE_TFT_BL   5
#define VIBEYE_TFT_BACKLIGHT_ACTIVE_HIGH 1
#define VIBEYE_TFT_ROTATION 1

// Button pin, UP: BOOT, OK: A1, DOWN: A2
#define UP_BUTTON_PIN  0
#define OK_BUTTON_PIN  1
#define DOWN_BUTTON_PIN 2

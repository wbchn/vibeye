#pragma once

// ESP32-C3 SuperMini + ST7789 SPI defaults. The UI is landscape (320x240).
// Confirm the silkscreen/module wiring before powering the display.
#ifndef VIBEYE_TFT_BL
#define VIBEYE_TFT_BL   5
#endif
#define VIBEYE_TFT_BACKLIGHT_ACTIVE_HIGH 1
#define VIBEYE_TFT_ROTATION 1

// Board-specific build configs may override these defaults.
#ifndef UP_BUTTON_PIN
#define UP_BUTTON_PIN  0
#endif
#ifndef OK_BUTTON_PIN
#define OK_BUTTON_PIN  1
#endif
#ifndef DOWN_BUTTON_PIN
#define DOWN_BUTTON_PIN 2
#endif

#pragma once

// ESP32-C3 SuperMini + ST7789 SPI defaults. The UI is landscape (320x240).
// Confirm the silkscreen/module wiring before powering the display.
#define VIBEYE_TFT_BL   10
#define VIBEYE_TFT_BACKLIGHT_ACTIVE_HIGH 1
#define VIBEYE_TFT_ROTATION 1

// Set to 1 if the panel has no CS pin connected.
#define VIBEYE_TFT_HAS_CS 1

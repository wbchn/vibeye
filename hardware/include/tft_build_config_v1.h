#pragma once

// TFT_eSPI is compiled as a separate library translation unit. These display
// macros must therefore be visible through the compiler command line, not only
// when the application includes src/config.h.
#define USER_SETUP_LOADED
#define USER_SETUP_INFO "ccsBuddy ST7789 ESP"
#define ST7789_DRIVER
#define TFT_RGB_ORDER TFT_BGR
#define TFT_WIDTH 240
#define TFT_HEIGHT 320
#define TFT_INVERSION_OFF
#define TFT_BACKLIGHT_ON HIGH
// #define TFT_SDA_READ
#define TFT_MISO -1
#define TFT_SCLK 4
#define TFT_MOSI 8
#define TFT_RST 10
#define TFT_DC 6
#define TFT_CS 7
#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_FONT4
#define LOAD_FONT6
#define LOAD_FONT7
#define LOAD_FONT8
#define LOAD_GFXFF
#define SMOOTH_FONT
#define SPI_FREQUENCY 20000000
#define SPI_READ_FREQUENCY 20000000
#define SPI_TOUCH_FREQUENCY 2500000

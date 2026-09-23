#pragma once

// TFT_eSPI is compiled as a separate library translation unit. These display
// macros must therefore be visible through the compiler command line.
#define USER_SETUP_LOADED
#define USER_SETUP_BUILTIN
#define ST7789_DRIVER
#define TFT_SCLK 4
#define TFT_MOSI 3
#define TFT_CS 7
#define TFT_DC 6
#define TFT_RST 9
#define TFT_BL 5
#define TFT_WIDTH 240
#define TFT_HEIGHT 320
#define TFT_RGB_ORDER TFT_BGR
#define TFT_INVERSION_OFF
#define LOAD_GLCD
#define TFT_SDA_READ
#define TFT_MISO -1
#define SPI_FREQUENCY 40000000

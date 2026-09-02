#pragma once
#include "board_pins.h"

// Wi-Fi
#define VIBEYE_WIFI_SSID "replace-with-wifi"
#define VIBEYE_WIFI_PASSWORD "replace-with-password"

// EMQX public broker. Change topic_prefix/device_id for every device.
#define VIBEYE_MQTT_HOST "broker.emqx.io"
#define VIBEYE_MQTT_PORT 1883
#define VIBEYE_MQTT_TOPIC_PREFIX "vibeye/host-01"
#define VIBEYE_MQTT_USERNAME ""
#define VIBEYE_MQTT_PASSWORD ""
#define VIBEYE_MQTT_CLIENT_ID "vibeye-tft-host-01"

#define VIBEYE_SCREEN_WIDTH 320
#define VIBEYE_SCREEN_HEIGHT 240
#define VIBEYE_KEYBAR_WIDTH 36
#define VIBEYE_MAX_SESSIONS 6
#define VIBEYE_MQTT_BUFFER 4096

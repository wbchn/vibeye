#pragma once
#include "board_pins.h"

// Runtime credentials are provisioned through the captive portal and stored
// in NVS.  Do not put Wi-Fi or MQTT passwords in this header.
#define VIBEYE_FIRMWARE_VERSION "2.0.0"
#define VIBEYE_PROTOCOL_VERSION 2
#define VIBEYE_PROVISION_AP_PREFIX "Vibeye-"
#define VIBEYE_MQTT_CA_CERT ""

#define VIBEYE_SCREEN_WIDTH 320
#define VIBEYE_SCREEN_HEIGHT 240
#define VIBEYE_KEYBAR_WIDTH 36
#define VIBEYE_MAX_SESSIONS 6
#define VIBEYE_MQTT_BUFFER 9216
#define VIBEYE_HOST_STALE_MS 45000UL
#define VIBEYE_TELEMETRY_MS 30000UL

#include <Arduino.h>
#if ARDUINO_USB_CDC_ON_BOOT
#include <HWCDC.h>
#endif
#include <time.h>
#include "device_store.h"
#include "input_controller.h"
#include "mqtt_transport.h"
#include "network_manager.h"
#include "ota_updater.h"
#include "protocol.h"
#include "provisioning.h"
#include "ui.h"

DeviceConfig deviceConfig;
DeviceState deviceState;
DeviceStore deviceStore;
Provisioning provisioning;
NetworkManager networkManager;
InputController inputController;
Ui ui(deviceState);
MqttTransport mqttTransport(deviceState, deviceStore);
OtaUpdater otaUpdater;
uint32_t lastInputMs = 0;

void setup() {
  Serial.begin(115200);
  ui.begin(); inputController.begin(); deviceStore.begin();
  String cached;
  if (deviceStore.load(cached) && applySnapshot(deviceState, reinterpret_cast<const uint8_t *>(cached.c_str()), cached.length()) == ParseResult::APPLIED) {
    deviceState.loadedFromCache = true; deviceState.hostStatus = "cached";
  }
  bool configured = provisioning.begin(deviceConfig);
  ui.setBrightness(deviceConfig.brightness);
  lastInputMs = millis();
  if (configured) {
    setenv("TZ", deviceConfig.timezone.c_str(), 1); tzset();
    networkManager.begin(deviceConfig); mqttTransport.begin(deviceConfig); otaUpdater.begin(deviceConfig);
  }
}

void loop() {
  uint32_t now = millis();
  provisioning.loop();
  if (!provisioning.active()) {
    networkManager.loop(now);
    mqttTransport.loop(now, networkManager.connected(), deviceState.mode);
    otaUpdater.loop(now, networkManager.connected());
  }
  InputAction action = inputController.poll(now, deviceState.mode == ViewMode::RESET_CONFIRM);
  if (action != InputAction::NONE) lastInputMs = now;
  bool sleeping = deviceConfig.sleepMinutes && now - lastInputMs >= static_cast<uint32_t>(deviceConfig.sleepMinutes) * 60000UL;
  if (now < deviceState.attentionUntilMs) { sleeping = false; lastInputMs = now; }
  ui.setSleeping(sleeping);
  if (action == InputAction::CONFIRM_RESET && deviceState.mode == ViewMode::RESET_CONFIRM) provisioning.clear();
  else ui.handleNavigation(static_cast<int>(action));
  ui.loop(now, networkManager.connected(), mqttTransport.connected());
  delay(5);
}

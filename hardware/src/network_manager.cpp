#include <WiFi.h>
#include "network_manager.h"

void NetworkManager::begin(const DeviceConfig &config) {
  config_ = &config;
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(false);
}

bool NetworkManager::connected() const { return WiFi.status() == WL_CONNECTED; }

uint32_t NetworkManager::retryInMs(uint32_t now) const { return nextAttemptMs_ > now ? nextAttemptMs_ - now : 0; }

void NetworkManager::connectNow(uint32_t now) {
  if (!config_) return;
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  if (connected()) return;
  WiFi.disconnect(false, false);
  connecting_ = false;
  backoffMs_ = 1000;
  nextAttemptMs_ = now;
}

void NetworkManager::loop(uint32_t now) {
  if (!config_) return;
  if (connected()) { connecting_ = false; backoffMs_ = 1000; return; }
  if (connecting_) {
    if (now - attemptStartedMs_ < 12000) return;
    WiFi.disconnect(false, false);
    connecting_ = false;
    nextAttemptMs_ = now + backoffMs_;
    backoffMs_ = min<uint32_t>(backoffMs_ * 2, 8000);
    return;
  }
  if (now < nextAttemptMs_) return;
  WiFi.begin(config_->wifiSsid.c_str(), config_->wifiPassword.c_str());
  connecting_ = true;
  attemptStartedMs_ = now;
}

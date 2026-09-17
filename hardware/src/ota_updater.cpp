#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <Update.h>
#include <WiFiClient.h>
#include <WiFiClientSecure.h>
#include <mbedtls/sha256.h>
#include "config.h"
#include "ota_updater.h"

static bool versionGreater(const String &candidate, const String &current) {
  int a[3]{0, 0, 0}, b[3]{0, 0, 0};
  if (sscanf(candidate.c_str(), "%d.%d.%d", &a[0], &a[1], &a[2]) != 3 ||
      sscanf(current.c_str(), "%d.%d.%d", &b[0], &b[1], &b[2]) != 3) return false;
  for (uint8_t i = 0; i < 3; ++i) { if (a[i] != b[i]) return a[i] > b[i]; }
  return false;
}

static bool beginHttp(HTTPClient &http, const String &url, WiFiClient &plain, WiFiClientSecure &secure) {
  if (url.startsWith("https://")) {
    const char *ca = VIBEYE_MQTT_CA_CERT;
    if (!strlen(ca)) return false;
    secure.setCACert(ca); return http.begin(secure, url);
  }
  return url.startsWith("http://") && http.begin(plain, url);
}

void OtaUpdater::loop(uint32_t now, bool networkReady) {
  if (!config_ || !config_->otaManifestUrl.length() || !networkReady || now < nextCheckMs_) return;
  nextCheckMs_ = now + 6UL * 60UL * 60UL * 1000UL;
  check();
}

bool OtaUpdater::check() {
  WiFiClient plain; WiFiClientSecure secure; HTTPClient http;
  if (!beginHttp(http, config_->otaManifestUrl, plain, secure)) return false;
  int code = http.GET();
  if (code != HTTP_CODE_OK || http.getSize() > 4096) { http.end(); return false; }
  DynamicJsonDocument manifest(2048);
  DeserializationError error = deserializeJson(manifest, http.getString()); http.end();
  if (error || String(manifest["target"] | "") != "esp32-c3-supermini") return false;
  String version = String(manifest["version"] | ""), url = String(manifest["url"] | ""), sha = String(manifest["sha256"] | "");
  size_t size = manifest["size"] | 0;
  if (!versionGreater(version, VIBEYE_FIRMWARE_VERSION) || !url.length() || sha.length() != 64 || !size) return false;
  if (!url.startsWith("http://") && !url.startsWith("https://")) {
    int slash = config_->otaManifestUrl.lastIndexOf('/');
    if (slash < 8) return false;
    url = config_->otaManifestUrl.substring(0, slash + 1) + url;
  }
  return install(url, sha, size);
}

bool OtaUpdater::install(const String &url, const String &expectedSha256, size_t size) {
  WiFiClient plain; WiFiClientSecure secure; HTTPClient http;
  if (!beginHttp(http, url, plain, secure)) return false;
  int code = http.GET();
  if (code != HTTP_CODE_OK || static_cast<size_t>(http.getSize()) != size || !Update.begin(size, U_FLASH)) { http.end(); return false; }
  mbedtls_sha256_context sha; mbedtls_sha256_init(&sha); mbedtls_sha256_starts_ret(&sha, 0);
  WiFiClient *stream = http.getStreamPtr();
  uint8_t buffer[1024]; size_t written = 0;
  uint32_t lastProgress = millis();
  while (written < size && http.connected() && millis() - lastProgress < 15000) {
    size_t available = stream->available();
    if (!available) { delay(1); continue; }
    size_t count = stream->readBytes(buffer, min(available, sizeof(buffer)));
    if (!count || Update.write(buffer, count) != count) break;
    mbedtls_sha256_update_ret(&sha, buffer, count); written += count; lastProgress = millis();
  }
  uint8_t digest[32]; mbedtls_sha256_finish_ret(&sha, digest); mbedtls_sha256_free(&sha); http.end();
  String actual;
  for (uint8_t byte : digest) { if (byte < 16) actual += '0'; actual += String(byte, HEX); }
  if (written != size || !actual.equalsIgnoreCase(expectedSha256)) { Update.abort(); return false; }
  if (!Update.end(true)) return false;
  ESP.restart(); return true;
}

#include <WiFi.h>
#include "config.h"
#include "provisioning.h"

static String htmlEscape(String value) {
  value.replace("&", "&amp;"); value.replace("<", "&lt;");
  value.replace(">", "&gt;"); value.replace("\"", "&quot;");
  return value;
}

bool Provisioning::begin(DeviceConfig &config) {
  config_ = &config;
  preferences_.begin("vibeye", false);
  uint64_t chip = ESP.getEfuseMac();
  config.deviceId = preferences_.getString("device_id", "");
  if (!config.deviceId.length()) {
    config.deviceId = "esp32-" + String(static_cast<uint32_t>(chip), HEX);
    preferences_.putString("device_id", config.deviceId);
  }
  config.wifiSsid = preferences_.getString("wifi_ssid", "");
  config.wifiPassword = preferences_.getString("wifi_pass", "");
  config.brokerHost = preferences_.getString("mqtt_host", "");
  config.brokerPort = preferences_.getUShort("mqtt_port", 1883);
  config.tls = preferences_.getBool("mqtt_tls", false);
  config.mqttUsername = preferences_.getString("mqtt_user", "");
  config.mqttPassword = preferences_.getString("mqtt_pass", "");
  config.hostId = preferences_.getString("host_id", "");
  config.deviceName = preferences_.getString("name", "Vibeye");
  config.timezone = preferences_.getString("timezone", "UTC0");
  config.otaManifestUrl = preferences_.getString("ota_url", "");
  config.brightness = preferences_.getUChar("brightness", 220);
  config.sleepMinutes = preferences_.getUShort("sleep_min", 0);
  if (!config.complete()) startPortal();
  return config.complete();
}

bool Provisioning::startPortal() {
  if (portalActive_) return true;
  if (!config_) return false;
  WiFi.persistent(false);
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  delay(100);
  WiFi.mode(WIFI_AP);
  WiFi.setSleep(false);
  WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t) {
    Serial.printf("provisioning: station connected clients=%u\n", WiFi.softAPgetStationNum());
  }, ARDUINO_EVENT_WIFI_AP_STACONNECTED);
  WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t) {
    Serial.printf("provisioning: station received IP clients=%u\n", WiFi.softAPgetStationNum());
  }, ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED);
  WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t) {
    Serial.printf("provisioning: station disconnected clients=%u\n", WiFi.softAPgetStationNum());
  }, ARDUINO_EVENT_WIFI_AP_STADISCONNECTED);
  delay(100);
  IPAddress apIp(192, 168, 4, 1);
  IPAddress subnet(255, 255, 255, 0);
  bool ipConfigured = WiFi.softAPConfig(apIp, apIp, subnet);
  String suffix = config_->deviceId.substring(config_->deviceId.length() > 6 ? config_->deviceId.length() - 6 : 0);
  apName_ = String(VIBEYE_PROVISION_AP_PREFIX) + suffix;
  bool apStarted = WiFi.softAP(apName_.c_str());
  delay(100);
  Serial.printf("provisioning: ap=%s started=%s ip_config=%s ip=%s\n",
    apName_.c_str(), apStarted ? "yes" : "no", ipConfigured ? "yes" : "no",
    WiFi.softAPIP().toString().c_str());
  if (!apStarted || !ipConfigured) {
    WiFi.softAPdisconnect(true);
    apName_ = "";
    return false;
  }
  if (!dns_.start(53, "*", WiFi.softAPIP())) {
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    apName_ = "";
    return false;
  }
  if (!routesConfigured_) {
    web_.on("/", HTTP_GET, [this] { showForm(); });
    web_.on("/save", HTTP_POST, [this] { saveForm(); });
    auto captive = [this] {
      web_.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/", true);
      web_.send(302, "text/plain", "");
    };
    web_.on("/generate_204", HTTP_GET, captive);
    web_.on("/gen_204", HTTP_GET, captive);
    web_.on("/hotspot-detect.html", HTTP_GET, captive);
    web_.on("/library/test/success.html", HTTP_GET, captive);
    web_.on("/connecttest.txt", HTTP_GET, captive);
    web_.on("/ncsi.txt", HTTP_GET, captive);
    web_.onNotFound([this] { web_.sendHeader("Location", "/", true); web_.send(302, "text/plain", ""); });
    routesConfigured_ = true;
  }
  web_.begin();
  portalActive_ = true;
  Serial.println("provisioning: dns and web ready");
  return true;
}

bool Provisioning::saveBrightness(uint8_t value) {
  if (!config_) return false;
  value = constrain(value, 20, 255);
  if (!preferences_.putUChar("brightness", value)) return false;
  config_->brightness = value;
  return true;
}

void Provisioning::showForm() {
  String page = "<!doctype html><meta charset=utf-8><meta name=viewport content='width=device-width'>"
    "<title>Vibeye setup</title><style>body{font:16px sans-serif;max-width:36rem;margin:2rem auto;padding:1rem}"
    "label{display:block;margin-top:1rem}input{width:100%;padding:.6rem;box-sizing:border-box}.warn{color:#a33}</style>"
    "<h1>Vibeye 配置</h1><p class=warn>仅使用可信局域网 Broker；建议启用 TLS、ACL 和设备独立凭据。</p><form method=post action=/save>";
  page += "<label>Wi-Fi SSID<input required name=ssid value='" + htmlEscape(config_->wifiSsid) + "'></label>";
  page += "<label>Wi-Fi 密码<input type=password name=wifi_password placeholder='不显示已保存密码'></label>";
  page += "<label>Broker 地址<input required name=broker value='" + htmlEscape(config_->brokerHost) + "'></label>";
  page += "<label>端口<input name=port type=number value='" + String(config_->brokerPort) + "'></label>";
  page += "<label><input style='width:auto' type=checkbox name=tls " + String(config_->tls ? "checked" : "") + "> MQTT TLS</label>";
  page += "<label>MQTT 用户名<input name=user value='" + htmlEscape(config_->mqttUsername) + "'></label>";
  page += "<label>MQTT 密码<input type=password name=mqtt_password placeholder='不显示已保存密码'></label>";
  page += "<label>订阅 host_id<input required name=host_id value='" + htmlEscape(config_->hostId) + "'></label>";
  page += "<label>设备名<input name=name value='" + htmlEscape(config_->deviceName) + "'></label>";
  page += "<label>时区 POSIX TZ<input name=timezone value='" + htmlEscape(config_->timezone) + "'></label>";
  page += "<label>OTA manifest URL（可选）<input name=ota_url value='" + htmlEscape(config_->otaManifestUrl) + "'></label>";
  page += "<label>亮度 20-255<input type=number min=20 max=255 name=brightness value='" + String(config_->brightness) + "'></label>";
  page += "<label>自动休眠分钟（0=关闭）<input type=number min=0 max=1440 name=sleep_min value='" + String(config_->sleepMinutes) + "'></label><p><button>保存并重启</button></p></form>";
  web_.send(200, "text/html; charset=utf-8", page);
}

void Provisioning::saveForm() {
  String ssid = web_.arg("ssid"), broker = web_.arg("broker"), hostId = web_.arg("host_id");
  bool safeHostId = hostId.length() > 0 && hostId.length() <= 64;
  for (size_t i = 0; safeHostId && i < hostId.length(); ++i) {
    char c = hostId[i]; safeHostId = isalnum(static_cast<unsigned char>(c)) || c == '.' || c == '_' || c == '-';
  }
  if (!ssid.length() || !broker.length() || !safeHostId) {
    web_.send(400, "text/plain; charset=utf-8", "缺少必填字段"); return;
  }
  preferences_.putString("wifi_ssid", ssid);
  if (web_.arg("wifi_password").length()) preferences_.putString("wifi_pass", web_.arg("wifi_password"));
  preferences_.putString("mqtt_host", broker);
  long requestedPort = web_.arg("port").toInt();
  preferences_.putUShort("mqtt_port", static_cast<uint16_t>(requestedPort > 0 && requestedPort <= 65535 ? requestedPort : 1883));
  preferences_.putBool("mqtt_tls", web_.hasArg("tls"));
  preferences_.putString("mqtt_user", web_.arg("user"));
  if (web_.arg("mqtt_password").length()) preferences_.putString("mqtt_pass", web_.arg("mqtt_password"));
  preferences_.putString("host_id", hostId);
  preferences_.putString("name", web_.arg("name"));
  preferences_.putString("timezone", web_.arg("timezone"));
  preferences_.putString("ota_url", web_.arg("ota_url"));
  preferences_.putUChar("brightness", constrain(web_.arg("brightness").toInt(), 20, 255));
  preferences_.putUShort("sleep_min", constrain(web_.arg("sleep_min").toInt(), 0, 1440));
  web_.send(200, "text/html; charset=utf-8", "<meta charset=utf-8><p>已保存，设备正在重启。</p>");
  delay(250); ESP.restart();
}

void Provisioning::loop() {
  if (!portalActive_) return;
  dns_.processNextRequest();
  web_.handleClient();
}

void Provisioning::clear() {
  preferences_.remove("wifi_ssid"); preferences_.remove("wifi_pass");
  preferences_.remove("mqtt_host"); preferences_.remove("mqtt_port"); preferences_.remove("mqtt_tls");
  preferences_.remove("mqtt_user"); preferences_.remove("mqtt_pass"); preferences_.remove("host_id");
  preferences_.remove("ota_url");
  delay(50); ESP.restart();
}

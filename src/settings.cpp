#include "settings.h"
#include <Arduino.h>
#include <Preferences.h>
#include "config.h"

static Preferences prefs;
static SemaphoreHandle_t lock;
static Home home;
static WifiLogin login;
static Options options;
static uint32_t optionsStamp = 1;

// Fingerprints of what config.h says, kept beside the saved choices so that
// editing config.h and uploading again takes effect.
static uint32_t fingerprint(const char* s, uint32_t h = 2166136261u) {
  for (; *s; s++) h = (h ^ (uint8_t)*s) * 16777619u;
  return (h ^ 0xFF) * 16777619u;
}
static uint32_t wifiFingerprint() { return fingerprint(WIFI_PASSWORD, fingerprint(WIFI_SSID)); }
static uint32_t homeFingerprint() {
  char buf[48];
  snprintf(buf, sizeof buf, "%.5f,%.5f", (double)HOME_LAT, (double)HOME_LON);
  return fingerprint(buf);
}

static Options defaultOptions() {
  Options o;
  o.brightness = BRIGHTNESS;
  o.rotation = SCREEN_ROTATION;
  o.sweepSeconds = (uint8_t)SWEEP_SECONDS;
  o.airfields = SHOW_AIRFIELDS;
  o.onGround = SHOW_ON_GROUND;
  strlcpy(o.printerIp, BAMBU_IP, sizeof o.printerIp);
  strlcpy(o.printerSerial, BAMBU_SERIAL, sizeof o.printerSerial);
  strlcpy(o.printerCode, BAMBU_ACCESS_CODE, sizeof o.printerCode);
  return o;
}

void settingsBegin() {
  lock = xSemaphoreCreateMutex();
  prefs.begin("setup");

  if (prefs.isKey("ssid") && prefs.getUInt("wifiCfg") == wifiFingerprint()) {
    prefs.getString("ssid", login.ssid, sizeof login.ssid);
    prefs.getString("password", login.password, sizeof login.password);
  } else if (strcmp(WIFI_SSID, "your-wifi-name")) {        // the example file's placeholder
    strlcpy(login.ssid, WIFI_SSID, sizeof login.ssid);
    strlcpy(login.password, WIFI_PASSWORD, sizeof login.password);
  }

  if (prefs.isKey("lat") && prefs.isKey("lon") && prefs.getUInt("homeCfg") == homeFingerprint()) {
    home.lat = prefs.getFloat("lat");
    home.lon = prefs.getFloat("lon");
    if (prefs.isKey("name")) prefs.getString("name", home.name, sizeof home.name);
    home.set = true;
  } else {
    home.lat = HOME_LAT;
    home.lon = HOME_LON;
    home.set = home.lat != 0 || home.lon != 0;             // 0, 0 is the placeholder
  }

  options = defaultOptions();
  if (prefs.isKey("bright")) options.brightness = prefs.getUChar("bright");
  if (prefs.isKey("rot")) options.rotation = prefs.getUChar("rot") & 3;
  if (prefs.isKey("sweep")) options.sweepSeconds = prefs.getUChar("sweep");
  if (prefs.isKey("fields")) options.airfields = prefs.getBool("fields");
  if (prefs.isKey("ground")) options.onGround = prefs.getBool("ground");
  if (prefs.isKey("bIp")) prefs.getString("bIp", options.printerIp, sizeof options.printerIp);
  if (prefs.isKey("bSerial")) prefs.getString("bSerial", options.printerSerial, sizeof options.printerSerial);
  if (prefs.isKey("bCode")) prefs.getString("bCode", options.printerCode, sizeof options.printerCode);
}

Home homeNow() {
  xSemaphoreTake(lock, portMAX_DELAY);
  Home h = home;
  xSemaphoreGive(lock);
  return h;
}

void saveHome(float lat, float lon, const char* name) {
  Home h;
  h.lat = lat;
  h.lon = lon;
  strlcpy(h.name, name, sizeof h.name);
  h.set = true;
  xSemaphoreTake(lock, portMAX_DELAY);
  home = h;
  xSemaphoreGive(lock);
  prefs.putFloat("lat", lat);
  prefs.putFloat("lon", lon);
  prefs.putString("name", h.name);
  prefs.putUInt("homeCfg", homeFingerprint());
}

WifiLogin wifiLogin() { return login; }

void saveWifiLogin(const WifiLogin& l) {
  login = l;
  prefs.putString("ssid", l.ssid);
  prefs.putString("password", l.password);
  prefs.putUInt("wifiCfg", wifiFingerprint());
}

Options optionsNow() {
  xSemaphoreTake(lock, portMAX_DELAY);
  Options o = options;
  xSemaphoreGive(lock);
  return o;
}

uint32_t optionsVersion() { return optionsStamp; }

void saveOptions(const Options& o) {
  xSemaphoreTake(lock, portMAX_DELAY);
  options = o;
  optionsStamp++;
  xSemaphoreGive(lock);
  prefs.putUChar("bright", o.brightness);
  prefs.putUChar("rot", o.rotation);
  prefs.putUChar("sweep", o.sweepSeconds);
  prefs.putBool("fields", o.airfields);
  prefs.putBool("ground", o.onGround);
  prefs.putString("bIp", o.printerIp);
  prefs.putString("bSerial", o.printerSerial);
  prefs.putString("bCode", o.printerCode);
}

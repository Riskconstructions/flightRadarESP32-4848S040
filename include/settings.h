#pragma once
#include <stdint.h>
#include <string.h>

// Wi-Fi login, location and options. They start from config.h; anything chosen
// on the screen is saved in flash and used instead.

struct Home {
  float lat = 0, lon = 0;
  char name[24] = "";          // the city, or empty when typed as coordinates
  bool set = false;
  bool sameSpot(const Home& o) const { return lat == o.lat && lon == o.lon && set == o.set; }
};

struct WifiLogin {
  char ssid[33] = "";
  char password[65] = "";
};

// Display and printer choices, all changeable on the device.
struct Options {
  uint8_t brightness = 200;    // backlight, 0-255
  uint8_t rotation = 0;        // quarter turns, 0-3
  uint8_t sweepSeconds = 6;    // time for one turn of the radar arm
  bool airfields = true;       // airfield names on the radar
  bool onGround = false;       // also show taxiing and parked aircraft
  char printerIp[40] = "";     // Bambu Lab printer on the local network
  char printerSerial[24] = "";
  char printerCode[12] = "";   // LAN access code
};

void settingsBegin();
Home homeNow();                // safe to call from any task
void saveHome(float lat, float lon, const char* name);
WifiLogin wifiLogin();
void saveWifiLogin(const WifiLogin& login);

Options optionsNow();          // safe to call from any task
uint32_t optionsVersion();     // changes every time the options are saved
void saveOptions(const Options& options);

// Built-in defaults. Everything here can also be changed on the device, in
// Settings, so a build needs no set-up. To change the defaults for your own
// build, copy config.example.h to config.local.h (ignored by git) and edit that.
#pragma once

#if __has_include("config.local.h")
#include "config.local.h"
#endif

// ---- Wi-Fi (2.4 GHz only). Left as the placeholder, it is chosen on the screen ----
#ifndef WIFI_SSID
#define WIFI_SSID      "your-wifi-name"
#endif
#ifndef WIFI_PASSWORD
#define WIFI_PASSWORD  "your-wifi-password"
#endif

// ---- Location, decimal degrees. 0, 0 means not set: it is chosen on the screen ----
#ifndef HOME_LAT
#define HOME_LAT   0.0000
#endif
#ifndef HOME_LON
#define HOME_LON   0.0000
#endif

// ---- Radar scale: km from the centre to the outer ring (ascending, 460 at most) ----
#ifndef RANGE_STEPS_KM
#define RANGE_STEPS_KM     { 5, 10, 25, 50, 100, 200, 400 }
#endif
#ifndef DEFAULT_RANGE_KM
#define DEFAULT_RANGE_KM   50
#endif

// ---- Display: starting values, changeable on the device ----
#ifndef SWEEP_SECONDS
#define SWEEP_SECONDS      6.0f
#endif
#ifndef BRIGHTNESS
#define BRIGHTNESS         200
#endif
#ifndef SCREEN_ROTATION
#define SCREEN_ROTATION    0
#endif
#ifndef SHOW_AIRFIELDS
#define SHOW_AIRFIELDS     true
#endif
#ifndef SHOW_ON_GROUND
#define SHOW_ON_GROUND     false
#endif

// ---- Data. adsb.fi allows one request a second, so do not go below 2000 ----
#ifndef POLL_INTERVAL_MS
#define POLL_INTERVAL_MS   5000
#endif

// ---- Bambu Lab A1 printer: starting values, changeable on the device ----
#ifndef BAMBU_IP
#define BAMBU_IP           ""
#endif
#ifndef BAMBU_SERIAL
#define BAMBU_SERIAL       ""
#endif
#ifndef BAMBU_ACCESS_CODE
#define BAMBU_ACCESS_CODE  ""
#endif

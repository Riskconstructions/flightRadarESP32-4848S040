// Aircraft radar for the Guition ESP32-4848S040. Settings are on the device;
// build-time defaults are in include/config.h.
#include <Arduino.h>
#include <Preferences.h>
#include "board.h"
#include "config.h"
#include "feed.h"
#include "net.h"
#include "ogn.h"
#include "options_ui.h"
#include "printer.h"
#include "route.h"
#include "settings.h"
#include "setup_ui.h"
#include "ui.h"
#include "ui_extra.h"
#include "weather.h"

// data/airfields.bin, built into the program
extern const uint8_t airfieldsStart[] asm("_binary_data_airfields_bin_start");
extern const uint8_t airfieldsEnd[] asm("_binary_data_airfields_bin_end");

static const float RANGES[] = RANGE_STEPS_KM;
static constexpr int RANGE_COUNT = sizeof RANGES / sizeof RANGES[0];

static Board lcd;
static LGFX_Sprite canvas(&lcd);
static Preferences prefs;

static std::vector<Aircraft> fromAdsb, fromOgn, aircraft;     // the last is what is shown
static Source source = Source::Both;
static int rangeIndex = 0;
// Side by side: settings, radar, weather, hourly forecast, printer. The two
// aircraft screens open from the radar, and the options from the settings menu.
enum class Screen : uint8_t { Radar, Details, AircraftFull, Weather, Hourly, Printer, Setup, Options };
static Screen screen = Screen::Radar;
static int hourlyPage = 0;
static Aircraft selected;
static uint32_t selectedSeenMs = 0;
static uint32_t optionsSeen = 0;
static uint8_t rotationNow = 0;

static void setRange(int index) {
  index = constrain(index, 0, RANGE_COUNT - 1);
  if (index == rangeIndex) return;
  rangeIndex = index;
  prefs.putFloat("range", RANGES[index]);
  feedSetRange(RANGES[index]);
  ognSetRange(RANGES[index]);
}

static void nextSource() {
  source = source == Source::Both ? Source::Adsb : source == Source::Adsb ? Source::Flarm : Source::Both;
  prefs.putUChar("source", (uint8_t)source);
  feedEnable(source != Source::Flarm);
  ognEnable(source != Source::Adsb);
  mergeAircraft(fromAdsb, fromOgn, source, aircraft);
}

static void openSetup(SetupPage page) {
  setupOpen(page);
  screen = Screen::Setup;
}

// Opens whichever chooser is needed to get the radar going.
static void openMissing() {
  openSetup(netConnected() && !homeNow().set ? SetupPage::Cities : SetupPage::Networks);
}

static void onTap(int x, int y) {
  switch (screen) {
    case Screen::Setup:
      if (setupPage() == SetupPage::Menu && inBox(OPTIONS_CHIP, x, y, 0)) {
        optionsOpen();
        screen = Screen::Options;
      } else {
        setupTap(x, y);
      }
      return;
    case Screen::Options:
      if (!optionsTap(x, y)) openSetup(SetupPage::Menu);
      return;
    case Screen::Weather:
      if (inBox(CHIP_RIGHT, x, y)) screen = Screen::Hourly;
      return;
    case Screen::Hourly:
      if (inBox(CHIP_LEFT, x, y)) screen = Screen::Weather;
      else if (inBox(CHIP_RIGHT, x, y)) screen = Screen::Printer;
      else hourlyPage ^= 1;                                   // 1-12 or 13-24
      return;
    case Screen::Printer:
      if (inBox(CHIP_LEFT, x, y)) screen = Screen::Hourly;
      return;
    case Screen::Details:
      screen = inBox(CHIP_DETAILS, x, y, 4) ? Screen::AircraftFull : Screen::Radar;
      return;
    case Screen::AircraftFull:
      screen = Screen::Radar;
      return;
    case Screen::Radar: break;
  }
  char hex[8];
  switch (radarHit(x, y, hex)) {
    case Hit::SwitchSource: nextSource(); break;
    case Hit::ZoomIn:  setRange(rangeIndex - 1); break;
    case Hit::ZoomOut: setRange(rangeIndex + 1); break;
    case Hit::Plane:
      for (const Aircraft& a : aircraft) {
        if (strcmp(a.hex, hex)) continue;
        selected = a;
        selectedSeenMs = millis();
        screen = Screen::Details;
        break;
      }
      break;
    case Hit::Message: openMissing(); break;
    case Hit::Nothing: break;
  }
}

static void onSwipe(bool left) {
  switch (screen) {
    case Screen::Radar:
      if (left) screen = Screen::Weather;
      else openSetup(SetupPage::Menu);
      break;
    case Screen::Weather:
      screen = left ? Screen::Hourly : Screen::Radar;
      break;
    case Screen::Hourly:
      screen = left ? Screen::Printer : Screen::Weather;
      break;
    case Screen::Printer:
      if (!left) screen = Screen::Hourly;
      break;
    case Screen::Details:
      screen = left ? Screen::AircraftFull : Screen::Radar;
      break;
    case Screen::AircraftFull:
      screen = left ? Screen::Radar : Screen::Details;
      break;
    case Screen::Setup: setupSwipe(left); break;
    case Screen::Options: break;
  }
}

struct Gesture { enum Kind : uint8_t { Tap, SwipeLeft, SwipeRight } kind; int16_t x, y; };
static QueueHandle_t gestures;

// Reports a swipe as soon as a finger has moved far enough sideways, or a tap
// when it lifts without having moved much.
static void pollTouch() {
  static constexpr int SWIPE_PX = 45, TAP_PX = 30;
  static bool down = false, swiped = false;
  static int startX, startY, moved;
  static uint32_t lastDownMs = 0;
  auto report = [](Gesture::Kind kind) {
    Gesture g { kind, (int16_t)startX, (int16_t)startY };
    xQueueSend(gestures, &g, 0);
  };
  int32_t x, y;
  if (lcd.getTouch(&x, &y)) {
    lastDownMs = millis();
    if (!down) {
      down = true;
      swiped = false;
      startX = x;
      startY = y;
      moved = 0;
    }
    int dx = x - startX, dy = y - startY;
    moved = max(moved, (int)max(abs(dx), abs(dy)));
    if (!swiped && abs(dx) >= SWIPE_PX && 2 * abs(dx) > 3 * abs(dy)) {
      swiped = true;
      report(dx < 0 ? Gesture::SwipeLeft : Gesture::SwipeRight);
    }
  } else if (down && millis() - lastDownMs > 60) {   // ignore momentary drop-outs
    down = false;
    if (!swiped && moved <= TAP_PX) report(Gesture::Tap);
  }
}

// Runs apart from the drawing, which is too slow to catch a quick flick.
static void touchTask(void*) {
  for (;;) {
    pollTouch();
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

static void handleGestures() {
  Gesture g;
  while (xQueueReceive(gestures, &g, 0)) {
    if (g.kind == Gesture::Tap) onTap(g.x, g.y);
    else onSwipe(g.kind == Gesture::SwipeLeft);
  }
}

void setup() {
  Serial.begin(115200);
  settingsBegin();
  Options opts = optionsNow();
  optionsSeen = optionsVersion();
  rotationNow = opts.rotation;
  lcd.init();
  lcd.setRotation(opts.rotation);
  lcd.setBrightness(opts.brightness);

  canvas.setColorDepth(16);
  canvas.setPsram(true);
  if (!canvas.createSprite(480, 480)) {
    lcd.setFont(&fonts::DejaVu18);
    lcd.drawString("PSRAM not found: check platformio.ini", 20, 230);
    while (true) delay(1000);
  }

  prefs.begin("radar");
  float saved = prefs.getFloat("range", DEFAULT_RANGE_KM);
  for (int i = 0; i < RANGE_COUNT; i++)
    if (fabsf(RANGES[i] - saved) < fabsf(RANGES[rangeIndex] - saved)) rangeIndex = i;

  uint8_t s = prefs.getUChar("source", (uint8_t)Source::Both);
  source = s <= (uint8_t)Source::Both ? (Source)s : Source::Both;

  netBegin();
  configTime(0, 0, "pool.ntp.org", "time.google.com");
  feedBegin(source != Source::Flarm, RANGES[rangeIndex]);
  ognBegin(source != Source::Adsb, RANGES[rangeIndex]);
  routeBegin();
  weatherBegin();
  printerBegin();
  if (!wifiLogin().ssid[0]) openSetup(SetupPage::Networks);
  else if (!homeNow().set) openSetup(SetupPage::Cities);
  gestures = xQueueCreate(8, sizeof(Gesture));
  xTaskCreatePinnedToCore(touchTask, "touch", 4096, nullptr, 2, nullptr, 1);   // above loop()
}

void loop() {
  netLoop();
  handleGestures();
  if (screen == Screen::Setup) {
    setupLoop();
    if (setupPage() == SetupPage::Closed) {
      screen = Screen::Radar;
      feedSetRange(RANGES[rangeIndex]);                       // fetch now, in case the location changed
    }
  }

  Options opts = optionsNow();
  if (optionsSeen != optionsVersion()) {                      // changed on the options screen
    optionsSeen = optionsVersion();
    lcd.setBrightness(opts.brightness);
    if (opts.rotation != rotationNow) {
      rotationNow = opts.rotation;
      lcd.setRotation(opts.rotation);
    }
  }

  bool changed = feedTake(fromAdsb);
  changed |= ognTake(fromOgn);
  if (changed) {
    mergeAircraft(fromAdsb, fromOgn, source, aircraft);
    for (const Aircraft& a : aircraft) {
      if (strcmp(a.hex, selected.hex)) continue;
      if (a.fixMs != selected.fixMs) selectedSeenMs = millis();
      selected = a;
      break;
    }
  }

  uint32_t now = millis();
  uint32_t good = source == Source::Flarm ? ognLastHeardMs() : feedLastGoodMs();
  Home home = homeNow();
  if (screen == Screen::Setup) {
    drawSetup(canvas);
    if (setupPage() == SetupPage::Menu) drawChip(canvas, OPTIONS_CHIP, "Display and printer settings >");
  } else if (screen == Screen::Options) {
    drawOptions(canvas);
  } else if (screen == Screen::Weather) {
    Weather w = weatherNow();
    drawWeather(canvas, w, millis());      // after weatherNow, so never earlier than its time stamp
    drawChip(canvas, CHIP_RIGHT, "Hourly >");
  } else if (screen == Screen::Hourly) {
    Weather w = weatherNow();
    drawHourly(canvas, w, hourlyPage, now);
  } else if (screen == Screen::Printer) {
    PrinterState ps = printerNow();
    drawPrinter(canvas, ps, now);
  } else if (screen == Screen::Details || screen == Screen::AircraftFull) {
    // Allow a few missed polls before calling it lost.
    int32_t unseen = (int32_t)(now - selectedSeenMs) / 1000;
    Route route;
    if (!selected.fromOgn) route = routeFor(selected.callsign);
    int32_t lost = unseen > (selected.fromOgn ? 40 : 20) ? unseen : 0;
    if (screen == Screen::Details) {
      drawDetails(canvas, selected, route, home.lat, home.lon, lost, now);
      drawChip(canvas, CHIP_DETAILS, "Full details >");
    } else {
      drawAircraftFull(canvas, selected, route, home.lat, home.lon, lost, now);
    }
  } else {
    const uint32_t turn = max<uint32_t>(1, opts.sweepSeconds) * 1000;
    RadarInfo info;
    info.rangeKm = RANGES[rangeIndex];
    info.homeLat = home.lat;
    info.homeLon = home.lon;
    info.sweepDeg = (now % turn) * 360.0f / turn;
    info.showGround = opts.onGround;
    info.mode = source;
    info.airfields = opts.airfields ? (const Airfield*)airfieldsStart : nullptr;
    info.airfieldCount = (airfieldsEnd - airfieldsStart) / sizeof(Airfield);
    info.canZoomIn = rangeIndex > 0;
    info.canZoomOut = rangeIndex < RANGE_COUNT - 1;
    bool noWifi = !wifiLogin().ssid[0], wifiLost = netDownMs() > 20000;
    info.message = noWifi            ? "No Wi-Fi set: tap to choose"
                   : wifiLost        ? "Wi-Fi not available: tap to choose"
                   : !netConnected() ? "Connecting to Wi-Fi"
                   : !home.set       ? "No location set: tap to choose"
                   : !good           ? "Waiting for aircraft data"
                                     : nullptr;
    info.messageTap = noWifi || wifiLost || (netConnected() && !home.set);
    static char credit[32];
    snprintf(credit, sizeof credit, "%s%s%s", source == Source::Flarm ? "" : feedSource(),
             source == Source::Both ? " + " : "", source == Source::Adsb ? "" : "glidernet.org");
    info.source = credit;
    info.dataAgeS = good ? (int32_t)(now - good) / 1000 : 0;
    drawRadar(canvas, aircraft, info, now);
  }
  canvas.pushSprite(0, 0);
  delay(1);
}

#include "ui_extra.h"
#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <string.h>

static constexpr float RAD = 0.017453293f;
static constexpr uint32_t SUN = 0xFFD24A, MOON = 0xD8E2F0, CLOUD = 0xB4C2CC, RAIN = 0x4FA8FF;
static const char* const POINTS[] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };

static void withCommas(char* out, size_t n, int32_t v) {
  int32_t a = v < 0 ? -v : v;
  const char* s = v < 0 ? "-" : "";
  if (a >= 1000) snprintf(out, n, "%s%d,%03d", s, (int)(a / 1000), (int)(a % 1000));
  else snprintf(out, n, "%s%d", s, (int)a);
}

static void whole(char* buf, size_t n, float v) {
  if (isnan(v)) snprintf(buf, n, "--");
  else snprintf(buf, n, "%d", (int)lroundf(v));
}

void drawChip(LGFX_Sprite& g, const Box& b, const char* text) {
  g.fillRoundRect(b.x, b.y, b.w, b.h, b.h / 2, PANEL);
  g.drawRoundRect(b.x, b.y, b.w, b.h, b.h / 2, RING_TEXT);
  g.setFont(&fonts::DejaVu12);
  g.setTextColor(TEXT);
  g.setTextDatum(textdatum_t::middle_center);
  g.drawString(text, b.x + b.w / 2, b.y + b.h / 2);
}

// A small label with its value underneath.
static void cell(LGFX_Sprite& g, int x, int y, const char* label, const char* value, int maxW, uint32_t colour = TEXT) {
  g.setTextDatum(textdatum_t::top_left);
  g.setFont(&fonts::DejaVu12);
  g.setTextColor(DIM);
  g.drawString(label, x, y);
  g.setFont(&fonts::DejaVu18);
  g.setTextColor(colour);
  drawFitted(g, value, x, y + 13, maxW);
}

// ---------------------------------------------------------------- hourly

// A weather symbol about 26 pixels across, centred on x, y.
static void miniIcon(LGFX_Sprite& g, int x, int y, int code, bool day, uint32_t back) {
  auto sky = [&](int cx, int cy, int r) {
    if (!day) {
      g.fillCircle(cx, cy, r, MOON);
      g.fillCircle(cx + r / 2, cy - r / 3, r - 1, back);
      return;
    }
    g.fillCircle(cx, cy, r, SUN);
    for (int i = 0; i < 8; i++) {
      float c = cosf(i * 45 * RAD), s = sinf(i * 45 * RAD);
      g.drawLine(cx + lroundf(c * (r + 3)), cy + lroundf(s * (r + 3)), cx + lroundf(c * (r + 6)),
                 cy + lroundf(s * (r + 6)), SUN);
    }
  };
  auto cloud = [&](int dy) {
    g.fillCircle(x - 7, y + dy + 3, 5, CLOUD);
    g.fillCircle(x, y + dy - 2, 7, CLOUD);
    g.fillCircle(x + 8, y + dy + 2, 5, CLOUD);
    g.fillRect(x - 7, y + dy + 3, 16, 5, CLOUD);
  };
  if (code < 0) return;
  if (code <= 1) return sky(x, y, 6);
  if (code == 2) {
    sky(x + 6, y - 6, 4);
    return cloud(3);
  }
  if (code == 3) return cloud(0);
  if (code == 45 || code == 48) {
    for (int i = 0; i < 3; i++) g.drawFastHLine(x - 11, y - 7 + i * 7, 22, CLOUD);
    return;
  }
  cloud(-5);
  if (code >= 95) {
    g.drawLine(x + 2, y + 5, x - 3, y + 10, SUN);
    g.drawLine(x - 3, y + 10, x + 3, y + 10, SUN);
    g.drawLine(x + 3, y + 10, x - 2, y + 15, SUN);
    return;
  }
  bool snow = (code >= 71 && code <= 77) || code == 85 || code == 86;
  for (int i = -1; i <= 1; i++) {
    if (snow) g.fillCircle(x + i * 7, y + 11, 2, TEXT);
    else g.drawLine(x + i * 7 + 1, y + 7, x + i * 7 - 1, y + 13, RAIN);
  }
}

void drawHourly(LGFX_Sprite& g, const Weather& w, int page, uint32_t nowMs) {
  char buf[48], a[12];
  g.fillScreen(BG);
  g.setTextDatum(textdatum_t::top_left);
  g.setFont(&fonts::DejaVu24);
  g.setTextColor(TEXT);
  g.drawString("Hourly forecast", 20, 12);
  drawChip(g, CHIP_LEFT, "< Weather");
  drawChip(g, CHIP_RIGHT, "Printer >");

  if (!w.valid || w.hourCount == 0) {
    g.setFont(&fonts::DejaVu18);
    g.setTextDatum(textdatum_t::middle_center);
    g.setTextColor(TEXT);
    g.drawString(w.failed ? "No forecast yet, will retry" : "Getting the forecast...", 240, 236);
    return;
  }

  g.setFont(&fonts::DejaVu12);
  g.setTextColor(DIM);
  g.setTextDatum(textdatum_t::top_right);
  g.drawString("Data: Open-Meteo.com", 460, 20);

  static const int X[] = { 14, 118, 166, 214, 262, 312, 380, 426 };
  static const char* const HEAD[] = { "Time", "Temp", "Feels", "Rain %", "mm", "Wind kt", "Gust", "Cloud %" };
  g.setTextDatum(textdatum_t::top_left);
  for (int i = 0; i < 8; i++) g.drawString(HEAD[i], X[i], 44);

  constexpr int TOP = 62, STEP = 31, ROWS = 12;
  int last = std::min(w.hourCount, page * ROWS + ROWS);
  for (int i = page * ROWS; i < last; i++) {
    const ForecastHour& f = w.hours[i];
    int y = TOP + (i - page * ROWS) * STEP, cy = y + 15;
    bool shaded = (i - page * ROWS) % 2 == 0;
    if (shaded) g.fillRoundRect(6, y, 468, 30, 6, PANEL);
    miniIcon(g, 92, cy, f.code, f.day, shaded ? PANEL : BG);

    g.setTextDatum(textdatum_t::middle_left);
    g.setFont(&fonts::DejaVu18);
    g.setTextColor(i == 0 ? ARM : TEXT);
    g.drawString(i == 0 ? "Now" : f.time, X[0], cy);
    g.setTextColor(TEXT);
    whole(a, sizeof a, f.temp);
    g.drawString(a, X[1], cy);
    g.setTextColor(DIM);
    whole(a, sizeof a, f.feels);
    g.drawString(a, X[2], cy);
    g.setTextColor(f.rainChance >= 40 ? RAIN : DIM);
    whole(a, sizeof a, f.rainChance);
    g.drawString(a, X[3], cy);
    if (f.rainMm >= 0.05f) snprintf(a, sizeof a, "%.1f", f.rainMm);
    else snprintf(a, sizeof a, "-");
    g.setTextColor(f.rainMm >= 0.05f ? RAIN : DIM);
    g.drawString(a, X[4], cy);
    if (isnan(f.wind)) snprintf(buf, sizeof buf, "--");
    else if (isnan(f.windFrom)) snprintf(buf, sizeof buf, "%d", (int)lroundf(f.wind));
    else snprintf(buf, sizeof buf, "%s %d", POINTS[(int)((f.windFrom + 22.5f) / 45) % 8], (int)lroundf(f.wind));
    g.setTextColor(TEXT);
    g.drawString(buf, X[5], cy);
    g.setTextColor(DIM);
    whole(a, sizeof a, f.gust);
    g.drawString(a, X[6], cy);
    whole(a, sizeof a, f.cloud);
    g.drawString(a, X[7], cy);
  }

  g.setFont(&fonts::DejaVu12);
  g.setTextColor(DIM);
  g.setTextDatum(textdatum_t::bottom_center);
  g.drawString(page == 0 ? "Temperatures in C   -   tap for the following 12 hours"
                         : "Temperatures in C   -   tap to go back", 240, 450);
}

// ---------------------------------------------------------------- printer

static const char* niceState(const char* s, uint32_t& colour) {
  colour = TEXT;
  if (!strcmp(s, "RUNNING")) { colour = ARM; return "Printing"; }
  if (!strcmp(s, "PAUSE")) { colour = LOW_AC; return "Paused"; }
  if (!strcmp(s, "FINISH")) { colour = HIGH_AC; return "Finished"; }
  if (!strcmp(s, "FAILED")) { colour = RED; return "Failed"; }
  if (!strcmp(s, "PREPARE")) { colour = MID_AC; return "Preparing"; }
  if (!strcmp(s, "IDLE")) { colour = DIM; return "Idle"; }
  return s[0] ? s : "--";
}

static void duration(char* buf, size_t n, int mins) {
  if (mins < 0) snprintf(buf, n, "--");
  else if (mins >= 60) snprintf(buf, n, "%d h %02d min", mins / 60, mins % 60);
  else snprintf(buf, n, "%d min", mins);
}

static void tempTile(LGFX_Sprite& g, int x, const char* label, float t, float target) {
  char buf[24];
  bool atTarget = !isnan(t) && !isnan(target) && target > 0 && fabsf(t - target) < 4;
  g.fillRoundRect(x, 164, 220, 84, 10, PANEL);
  g.setTextDatum(textdatum_t::top_left);
  g.setFont(&fonts::DejaVu18);
  g.setTextColor(DIM);
  g.drawString(label, x + 14, 170);
  g.setFont(&fonts::DejaVu40);
  g.setTextColor(isnan(t) ? DIM : atTarget ? ARM : t > 50 ? LOW_AC : TEXT);
  g.setTextDatum(textdatum_t::baseline_left);
  whole(buf, sizeof buf, t);
  int w = g.drawString(buf, x + 14, 238);
  g.setFont(&fonts::DejaVu18);
  g.setTextColor(DIM);
  if (!isnan(target) && target > 0) snprintf(buf, sizeof buf, "/ %d", (int)lroundf(target));
  else snprintf(buf, sizeof buf, "/ off");
  g.drawString(buf, x + 22 + w, 238);
}

static void percentText(char* buf, size_t n, int v) {
  if (v < 0) snprintf(buf, n, "--");
  else snprintf(buf, n, "%d%%", v);
}

void drawPrinter(LGFX_Sprite& g, const PrinterState& p, uint32_t nowMs) {
  char buf[64];
  g.fillScreen(BG);
  g.setTextDatum(textdatum_t::top_left);
  g.setFont(&fonts::DejaVu24);
  g.setTextColor(TEXT);
  g.drawString("Printer", 20, 12);
  drawChip(g, CHIP_LEFT, "< Hourly");
  g.setFont(&fonts::DejaVu12);
  g.setTextColor(DIM);
  g.setTextDatum(textdatum_t::bottom_center);
  g.drawString("Bambu Lab A1   -   local network", 240, 450);

  g.setFont(&fonts::DejaVu18);
  g.setTextDatum(textdatum_t::middle_center);
  g.setTextColor(TEXT);
  if (!p.configured) {
    g.drawString("Printer not set up", 240, 200);
    g.setFont(&fonts::DejaVu12);
    g.setTextColor(DIM);
    g.drawString("Add BAMBU_IP, BAMBU_SERIAL and BAMBU_ACCESS_CODE", 240, 236);
    g.drawString("to include/config.h, then upload again.", 240, 254);
    return;
  }
  if (!p.valid) {
    g.drawString(p.status[0] ? p.status : "Connecting to printer", 240, 236);
    return;
  }

  g.setFont(&fonts::DejaVu12);
  g.setTextDatum(textdatum_t::top_right);
  if (p.connected) {
    g.setTextColor(ARM);
    g.drawString("Live", 460, 20);
  } else {
    g.setTextColor(RED);
    snprintf(buf, sizeof buf, "%s, last data %d s ago", p.status[0] ? p.status : "Offline",
             (int)((nowMs - p.updatedMs) / 1000));
    g.drawString(buf, 460, 20);
  }

  uint32_t colour;
  const char* state = niceState(p.state, colour);
  g.setTextDatum(textdatum_t::top_left);
  g.setFont(&fonts::DejaVu24);
  g.setTextColor(colour);
  g.drawString(state, 20, 46);
  g.setFont(&fonts::DejaVu18);
  g.setTextDatum(textdatum_t::top_right);
  if (p.printError) {
    g.setTextColor(RED);
    snprintf(buf, sizeof buf, "Error %X", (unsigned)p.printError);
  } else {
    static const char* const SPEEDS[] = { "Silent", "Standard", "Sport", "Ludicrous" };
    g.setTextColor(DIM);
    snprintf(buf, sizeof buf, "Speed: %s", p.speedLevel >= 1 && p.speedLevel <= 4 ? SPEEDS[p.speedLevel - 1] : "--");
  }
  g.drawString(buf, 460, 50);
  g.setTextDatum(textdatum_t::top_left);
  g.setTextColor(TEXT);
  drawFitted(g, p.job[0] ? p.job : "No job", 20, 80, 440);

  // Progress
  g.drawRoundRect(20, 108, 440, 18, 6, RING_TEXT);
  if (p.percent > 0) g.fillRoundRect(21, 109, std::min(438, p.percent * 438 / 100), 16, 5, colour == TEXT ? ARM : colour);
  g.setTextDatum(textdatum_t::top_left);
  g.setFont(&fonts::DejaVu18);
  g.setTextColor(TEXT);
  percentText(buf, sizeof buf, p.percent);
  g.drawString(buf, 20, 132);
  if (p.totalLayers > 0) snprintf(buf, sizeof buf, "Layer %d / %d", p.layer < 0 ? 0 : p.layer, p.totalLayers);
  else snprintf(buf, sizeof buf, "Layer --");
  g.setTextDatum(textdatum_t::top_center);
  g.drawString(buf, 240, 132);
  char left[24];
  duration(left, sizeof left, p.remainingMin);
  snprintf(buf, sizeof buf, "%s left", left);
  g.setTextDatum(textdatum_t::top_right);
  g.drawString(buf, 460, 132);

  tempTile(g, 14, "Nozzle, C", p.nozzle, p.nozzleTarget);
  tempTile(g, 246, "Bed, C", p.bed, p.bedTarget);

  // Fans and link
  percentText(buf, sizeof buf, p.fanPart);
  cell(g, 20, 256, "Part cooling fan", buf, 140);
  percentText(buf, sizeof buf, p.fanAux);
  cell(g, 170, 256, "Aux fan", buf, 140);
  percentText(buf, sizeof buf, p.fanHeatbreak);
  cell(g, 320, 256, "Heatbreak fan", buf, 140);
  if (isnan(p.nozzleDia)) snprintf(buf, sizeof buf, "--");
  else snprintf(buf, sizeof buf, "%.1f mm", p.nozzleDia);
  cell(g, 20, 292, "Nozzle size", buf, 140);
  if (p.wifiDbm) snprintf(buf, sizeof buf, "%d dBm", p.wifiDbm);
  else snprintf(buf, sizeof buf, "--");
  cell(g, 170, 292, "Printer Wi-Fi", buf, 140);
  snprintf(buf, sizeof buf, "%d s ago", (int)((nowMs - p.updatedMs) / 1000));
  cell(g, 320, 292, "Last report", buf, 140);

  // Filament in the AMS
  g.setFont(&fonts::DejaVu12);
  g.setTextColor(DIM);
  g.setTextDatum(textdatum_t::top_left);
  g.drawString("AMS", 20, 330);
  if (!isnan(p.amsTemp) || p.amsHumidity >= 0) {
    int n = 0;
    if (!isnan(p.amsTemp)) n = snprintf(buf, sizeof buf, "%.0f C   ", p.amsTemp);
    if (p.amsHumidity >= 0) snprintf(buf + n, sizeof buf - n, "humidity level %d", p.amsHumidity);
    g.setTextDatum(textdatum_t::top_right);
    g.drawString(buf, 460, 330);
  }
  for (int i = 0; i < 4; i++) {
    const AmsSlot& s = p.slots[i];
    int x = 14 + i * 115, y = 346, w = 107;
    g.fillRoundRect(x, y, w, 92, 10, PANEL);
    g.drawRoundRect(x, y, w, 92, 10, p.trayNow == i ? ARM : RING);
    g.setTextDatum(textdatum_t::top_center);
    g.setFont(&fonts::DejaVu18);
    if (!s.present) {
      g.setTextColor(DIM);
      g.drawString("Empty", x + w / 2, y + 36);
      continue;
    }
    g.fillRoundRect(x + 8, y + 8, w - 16, 22, 6, s.rgb);
    g.setTextColor(TEXT);
    drawFitted(g, s.type[0] ? s.type : "Unknown", x + 8, y + 36, w - 16);
    g.setFont(&fonts::DejaVu12);
    g.setTextColor(DIM);
    g.setTextDatum(textdatum_t::top_left);
    drawFitted(g, s.brand, x + 8, y + 58, w - 16);
    if (s.remain >= 0) snprintf(buf, sizeof buf, "%d%% left", s.remain);
    else snprintf(buf, sizeof buf, "level unknown");
    g.drawString(buf, x + 8, y + 74);
  }
  if (p.external.present) {
    g.fillCircle(26, 446, 5, p.external.rgb);
    g.setFont(&fonts::DejaVu12);
    g.setTextColor(DIM);
    g.setTextDatum(textdatum_t::middle_left);
    snprintf(buf, sizeof buf, "External spool: %s%s%s", p.external.type, p.external.brand[0] ? "  -  " : "", p.external.brand);
    g.drawString(buf, 38, 446);
  }
}

// ---------------------------------------------------------------- aircraft

static const char* categoryName(const char* c) {
  static const struct { const char* code; const char* name; } NAMES[] = {
    { "A1", "A1 Light" }, { "A2", "A2 Small" }, { "A3", "A3 Large" }, { "A4", "A4 High vortex" },
    { "A5", "A5 Heavy" }, { "A6", "A6 High perf." }, { "A7", "A7 Rotorcraft" }, { "B1", "B1 Glider" },
    { "B2", "B2 Balloon" }, { "B4", "B4 Ultralight" }, { "B6", "B6 Drone" }, { "C1", "C1 Emergency veh." },
    { "C2", "C2 Service veh." } };
  for (const auto& n : NAMES)
    if (!strcmp(c, n.code)) return n.name;
  return c[0] ? c : "--";
}

static void feetText(char* buf, size_t n, int32_t v) {
  if (v == NO_VALUE) { snprintf(buf, n, "--"); return; }
  withCommas(buf, n, v);
  strncat(buf, " ft", n - strlen(buf) - 1);
}

static void knotsText(char* buf, size_t n, int32_t v) {
  if (v == NO_VALUE) snprintf(buf, n, "--");
  else snprintf(buf, n, "%d kt", (int)v);
}

void drawAircraftFull(LGFX_Sprite& g, const Aircraft& a, const Route& route, float homeLat, float homeLon,
                      int32_t lostForS, uint32_t nowMs) {
  char b[64];
  float lat, lon;
  positionNow(a, nowMs, lat, lon);
  bool found = !a.fromOgn && route.state == Route::Found;
  g.fillScreen(BG);

  g.setTextDatum(textdatum_t::top_left);
  g.setFont(&fonts::DejaVu40);
  g.setTextColor(a.emergency() ? RED : TEXT);
  drawFitted(g, a.name(), 16, 4, lostForS > 0 || a.emergency() ? 280 : 448);
  g.setFont(&fonts::DejaVu18);
  g.setTextColor(ARM);
  drawFitted(g, a.desc[0] ? a.desc : a.type[0] ? a.type : "Type not known", 16, 48, 448);
  g.setTextColor(DIM);
  if (a.fromOgn) snprintf(b, sizeof b, "Seen by the Open Glider Network");
  else if (found) snprintf(b, sizeof b, "%s%s%s to %s", route.airline, route.airline[0] ? ", " : "", route.from, route.to);
  else snprintf(b, sizeof b, "%s", a.owner);
  if (b[0]) drawFitted(g, b, 16, 70, 448);

  if (lostForS > 0 || a.emergency()) {
    g.setFont(&fonts::DejaVu12);
    g.setTextDatum(textdatum_t::top_right);
    g.setTextColor(RED);
    if (lostForS > 0) snprintf(b, sizeof b, "Signal lost %d s ago", (int)lostForS);
    else snprintf(b, sizeof b, "EMERGENCY %s", a.squawk);
    g.drawString(b, 464, 18);
  }

  static constexpr int COLX[3] = { 16, 168, 320 }, CW = 142, ROW0 = 98, STEP = 36;
  auto at = [&](int col, int row, const char* label, const char* value, int w = 142, uint32_t colour = TEXT) {
    cell(g, COLX[col], ROW0 + row * STEP, label, value, w, colour);
  };

  at(0, 0, a.fromOgn ? "FLARM / OGN ID" : "ICAO address", a.hex[0] ? a.hex : "--");
  at(1, 0, "Registration", a.reg[0] ? a.reg : "--");
  at(2, 0, a.fromOgn ? "Competition no." : "Type code", a.fromOgn ? (a.compNo[0] ? a.compNo : "--") : (a.type[0] ? a.type : "--"));
  at(0, 1, "Category", categoryName(a.category));
  at(1, 1, "Squawk", a.squawk[0] ? a.squawk : "--", CW, a.emergency() ? RED : TEXT);
  at(2, 1, "Military", a.fromOgn ? "--" : a.military ? "Yes" : "No");

  if (a.onGround) snprintf(b, sizeof b, "On ground");
  else feetText(b, sizeof b, a.heightFt);
  at(0, 2, "Barometric height", b);
  feetText(b, sizeof b, a.gpsHeightFt);
  at(1, 2, "GPS height", b);
  feetText(b, sizeof b, a.navAltFt);
  at(2, 2, "Selected altitude", b);

  knotsText(b, sizeof b, a.speedKt);
  at(0, 3, "Ground speed", b);
  knotsText(b, sizeof b, a.iasKt);
  at(1, 3, "Indicated airspeed", b);
  knotsText(b, sizeof b, a.tasKt);
  at(2, 3, "True airspeed", b);

  if (isnan(a.mach)) snprintf(b, sizeof b, "--");
  else snprintf(b, sizeof b, "%.3f", a.mach);
  at(0, 4, "Mach", b);
  if (a.track < 0) snprintf(b, sizeof b, "--");
  else snprintf(b, sizeof b, "%03d deg", (int)lroundf(a.track) % 360);
  at(1, 4, "True track", b);
  if (isnan(a.magHeading)) snprintf(b, sizeof b, "--");
  else snprintf(b, sizeof b, "%03d deg", (int)lroundf(a.magHeading) % 360);
  at(2, 4, "Magnetic heading", b);

  if (a.climbFpm == NO_VALUE) snprintf(b, sizeof b, "--");
  else if (abs(a.climbFpm) < (a.glider ? 20 : 100)) snprintf(b, sizeof b, "Level");
  else if (a.glider) snprintf(b, sizeof b, "%s %.1f kt", a.climbFpm > 0 ? "Up" : "Down", abs(a.climbFpm) / 101.27f);
  else {
    char n[16];
    withCommas(n, sizeof n, abs(a.climbFpm));
    snprintf(b, sizeof b, "%s %s fpm", a.climbFpm > 0 ? "Up" : "Down", n);
  }
  at(0, 5, "Climb or descent", b);
  if (isnan(a.roll)) snprintf(b, sizeof b, "--");
  else if (fabsf(a.roll) < 1) snprintf(b, sizeof b, "Level");
  else snprintf(b, sizeof b, "%s %d deg", a.roll < 0 ? "Left" : "Right", (int)lroundf(fabsf(a.roll)));
  at(1, 5, "Bank angle", b);
  if (isnan(a.navQnh)) snprintf(b, sizeof b, "--");
  else snprintf(b, sizeof b, "%.1f hPa", a.navQnh);
  at(2, 5, "Altimeter setting", b);

  if (isnan(a.windKt) || isnan(a.windDir)) snprintf(b, sizeof b, "--");
  else snprintf(b, sizeof b, "%03d / %d kt", (int)lroundf(a.windDir) % 360, (int)lroundf(a.windKt));
  at(0, 6, "Wind at aircraft", b);
  if (isnan(a.oatC)) snprintf(b, sizeof b, "--");
  else snprintf(b, sizeof b, "%d C", (int)lroundf(a.oatC));
  at(1, 6, "Outside air temp", b);
  if (isnan(a.rssi)) snprintf(b, sizeof b, "--");
  else snprintf(b, sizeof b, "%.1f dB", a.rssi);
  at(2, 6, "Signal strength", b);

  at(0, 7, "Autopilot modes", a.navModes[0] ? a.navModes : "--", 448);

  snprintf(b, sizeof b, "%.4f, %.4f", lat, lon);
  at(0, 8, "Position", b, 290);
  Polar p = polarFrom(homeLat, homeLon, lat, lon);
  snprintf(b, sizeof b, "%.1f km %s", p.km, POINTS[(int)((p.bearing + 22.5f) / 45) % 8]);
  at(2, 8, "From you", b);

  g.fillRoundRect(14, 428, 452, 44, 10, PANEL);
  g.drawRoundRect(14, 428, 452, 44, 10, RING_TEXT);
  g.setFont(&fonts::DejaVu18);
  g.setTextColor(TEXT);
  g.setTextDatum(textdatum_t::middle_center);
  g.drawString("Tap for radar   -   swipe right for summary", 240, 450);
}

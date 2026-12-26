#include "options_ui.h"
#include <algorithm>
#include <stdio.h>
#include <string.h>
#include "settings.h"

enum OptId : int { OBack = 1, ORowFirst = 100, ODimmer = 200, OBrighter, ODelete = 300, OShift, ODone };
struct OptHit { Box box; int id; };
static std::vector<OptHit> hits;               // of the page last drawn

static Options opts;
static bool editing = false, shifted = false;
static int field = 0;                          // 0 address, 1 serial number, 2 access code
static char text[40];

static char* fieldText() { return field == 0 ? opts.printerIp : field == 1 ? opts.printerSerial : opts.printerCode; }
static size_t fieldSize() {
  return field == 0 ? sizeof opts.printerIp : field == 1 ? sizeof opts.printerSerial : sizeof opts.printerCode;
}

void optionsOpen() {
  opts = optionsNow();
  editing = false;
  hits.clear();
}

static void typed(int c) {
  size_t len = strlen(text);
  if (c == ODelete) {
    if (len) text[len - 1] = 0;
    return;
  }
  if (len + 1 >= fieldSize()) return;
  text[len] = c;
  text[len + 1] = 0;
  shifted = false;
}

bool optionsTap(int x, int y) {
  int id = 0;
  for (const OptHit& h : hits)
    if (x >= h.box.x && x < h.box.x + h.box.w && y >= h.box.y && y < h.box.y + h.box.h) id = h.id;
  if (!id) return true;

  if (id == OBack) {
    if (!editing) return false;
    editing = false;
    hits.clear();
    return true;
  }
  if (editing) {
    if (id == OShift) shifted = !shifted;
    else if (id == ODone) {
      strlcpy(fieldText(), text, fieldSize());
      saveOptions(opts);
      editing = false;
      hits.clear();
    } else typed(id);
    return true;
  }

  static const uint8_t SWEEPS[] = { 3, 6, 10, 20 };
  switch (id) {
    case ODimmer:   opts.brightness = (uint8_t)std::max(25, (int)opts.brightness - 25); break;
    case OBrighter: opts.brightness = (uint8_t)std::min(255, (int)opts.brightness + 25); break;
    case ORowFirst + 1: opts.rotation = (opts.rotation + 1) & 3; break;
    case ORowFirst + 2: {
      uint8_t next = SWEEPS[0];
      for (uint8_t s : SWEEPS)
        if (s > opts.sweepSeconds) { next = s; break; }
      opts.sweepSeconds = next;
      break;
    }
    case ORowFirst + 3: opts.airfields = !opts.airfields; break;
    case ORowFirst + 4: opts.onGround = !opts.onGround; break;
    case ORowFirst + 5:
    case ORowFirst + 6:
    case ORowFirst + 7:
      field = id - ORowFirst - 5;
      strlcpy(text, fieldText(), sizeof text);
      editing = true;
      shifted = false;
      hits.clear();
      return true;
    default: return true;
  }
  saveOptions(opts);
  return true;
}

// ---------------------------------------------------------------- drawing

static void rowBox(LGFX_Sprite& g, int i, const char* label) {
  int y = 58 + i * 50;
  g.fillRoundRect(8, y, 464, 44, 8, PANEL);
  g.drawRoundRect(8, y, 464, 44, 8, RING);
  g.setFont(&fonts::DejaVu18);
  g.setTextDatum(textdatum_t::middle_left);
  g.setTextColor(TEXT);
  g.drawString(label, 22, y + 23);
}

static void rowValue(LGFX_Sprite& g, int i, const char* value, uint32_t colour) {
  g.setFont(&fonts::DejaVu18);
  g.setTextDatum(textdatum_t::top_left);
  g.setTextColor(colour);
  int w = std::min((int)g.textWidth(value), 250);
  drawFitted(g, value, 458 - w, 58 + i * 50 + 13, 250);
}

static void tapRow(int i) { hits.push_back({ { 8, 58 + i * 50, 464, 44 }, ORowFirst + i }); }

static void stepButton(LGFX_Sprite& g, int x, int y, const char* label, int id) {
  g.fillRoundRect(x, y + 4, 64, 36, 8, BG);
  g.drawRoundRect(x, y + 4, 64, 36, 8, RING_TEXT);
  g.setTextDatum(textdatum_t::middle_center);
  g.setTextColor(TEXT);
  g.drawString(label, x + 32, y + 23);
  hits.push_back({ { x - 6, y, 76, 44 }, id });
}

static void key(LGFX_Sprite& g, int x, int y, int w, int h, int id, const char* label, uint32_t colour) {
  g.fillRoundRect(x + 2, y + 2, w - 4, h - 4, 6, PANEL);
  g.drawRoundRect(x + 2, y + 2, w - 4, h - 4, 6, RING);
  g.setTextDatum(textdatum_t::middle_center);
  g.setTextColor(colour);
  g.drawString(label, x + w / 2, y + h / 2 + 1);
  hits.push_back({ { x, y, w, h }, id });
}

static void keyRow(LGFX_Sprite& g, const char* chars, int x, int y) {
  char label[2] = "";
  for (; *chars; chars++, x += 48) {
    label[0] = shifted && *chars >= 'a' && *chars <= 'z' ? *chars - 32 : *chars;
    key(g, x, y, 48, 54, label[0], label, TEXT);
  }
}

static void keyboard(LGFX_Sprite& g) {
  constexpr int TOP = 206, H = 54;
  g.setFont(&fonts::DejaVu24);
  keyRow(g, "1234567890", 0, TOP);
  keyRow(g, "qwertyuiop", 0, TOP + H);
  keyRow(g, "asdfghjkl", 24, TOP + 2 * H);
  keyRow(g, "zxcvbnm", 72, TOP + 3 * H);
  key(g, 0, TOP + 4 * H, 60, H, '.', ".", TEXT);
  key(g, 60, TOP + 4 * H, 60, H, '-', "-", TEXT);
  key(g, 120, TOP + 4 * H, 60, H, '_', "_", TEXT);
  g.setFont(&fonts::DejaVu18);
  key(g, 0, TOP + 3 * H, 72, H, OShift, "Shift", shifted ? ARM : DIM);
  key(g, 408, TOP + 3 * H, 72, H, ODelete, "Del", DIM);
  key(g, 180, TOP + 4 * H, 180, H, ' ', "space", DIM);
  key(g, 360, TOP + 4 * H, 120, H, ODone, "Save", ARM);
}

static void drawEdit(LGFX_Sprite& g) {
  static const char* const TITLES[] = { "Printer address", "Printer serial number", "Printer access code" };
  static const char* const HINTS[] = {
    "The printer's IP address on your Wi-Fi, e.g. 192.168.1.50",
    "Printer settings > Device, or the sticker on the printer",
    "Printer settings > WLAN. Capital letters matter" };
  g.setFont(&fonts::DejaVu18);
  g.setTextDatum(textdatum_t::middle_center);
  g.setTextColor(TEXT);
  g.drawString(TITLES[field], 240, 30);

  g.setTextDatum(textdatum_t::top_left);
  g.setTextColor(DIM);
  drawFitted(g, "Type it exactly as the printer shows it", 16, 66, 448);
  g.fillRoundRect(14, 96, 452, 52, 8, PANEL);
  g.drawRoundRect(14, 96, 452, 52, 8, RING_TEXT);
  g.setFont(&fonts::DejaVu24);
  const char* shown = text;
  while (g.textWidth(shown) > 420) shown++;
  g.setTextColor(TEXT);
  g.drawString(shown, 24, 110);
  g.fillRect(27 + g.textWidth(shown), 106, 2, 32, ARM);
  g.setFont(&fonts::DejaVu12);
  g.setTextColor(DIM);
  g.drawString(HINTS[field], 16, 160);
  keyboard(g);
}

void drawOptions(LGFX_Sprite& g) {
  hits.clear();
  g.fillScreen(BG);
  g.setFont(&fonts::DejaVu18);
  g.fillRoundRect(8, 8, 84, 42, 8, PANEL);
  g.drawRoundRect(8, 8, 84, 42, 8, RING_TEXT);
  g.setTextDatum(textdatum_t::middle_center);
  g.setTextColor(TEXT);
  g.drawString(editing ? "Cancel" : "Back", 50, 30);
  hits.push_back({ { 8, 8, 84, 42 }, OBack });

  if (editing) {
    drawEdit(g);
    return;
  }
  g.setTextDatum(textdatum_t::middle_center);
  g.setTextColor(TEXT);
  g.drawString("Display and printer", 250, 30);

  char buf[48];
  rowBox(g, 0, "Brightness");
  snprintf(buf, sizeof buf, "%d%%", opts.brightness * 100 / 255);
  g.setTextDatum(textdatum_t::middle_center);
  g.setTextColor(ARM);
  g.drawString(buf, 340, 58 + 23);
  g.setFont(&fonts::DejaVu24);
  stepButton(g, 236, 58, "-", ODimmer);
  stepButton(g, 380, 58, "+", OBrighter);
  g.setFont(&fonts::DejaVu18);

  rowBox(g, 1, "Screen rotation");
  snprintf(buf, sizeof buf, "%d deg", opts.rotation * 90);
  rowValue(g, 1, buf, ARM);
  tapRow(1);

  rowBox(g, 2, "Radar arm, one turn");
  snprintf(buf, sizeof buf, "%d s", opts.sweepSeconds);
  rowValue(g, 2, buf, ARM);
  tapRow(2);

  rowBox(g, 3, "Airfield names");
  rowValue(g, 3, opts.airfields ? "On" : "Off", opts.airfields ? ARM : DIM);
  tapRow(3);

  rowBox(g, 4, "Parked aircraft");
  rowValue(g, 4, opts.onGround ? "Shown" : "Hidden", opts.onGround ? ARM : DIM);
  tapRow(4);

  rowBox(g, 5, "Printer address");
  rowValue(g, 5, opts.printerIp[0] ? opts.printerIp : "Not set", opts.printerIp[0] ? TEXT : DIM);
  tapRow(5);

  rowBox(g, 6, "Printer serial number");
  rowValue(g, 6, opts.printerSerial[0] ? opts.printerSerial : "Not set", opts.printerSerial[0] ? TEXT : DIM);
  tapRow(6);

  rowBox(g, 7, "Printer access code");
  rowValue(g, 7, opts.printerCode[0] ? "********" : "Not set", opts.printerCode[0] ? TEXT : DIM);
  tapRow(7);
}

#pragma once
#include "printer.h"
#include "theme.h"
#include "ui.h"

// Small buttons along the bottom edge, used to move between screens.
constexpr Box CHIP_LEFT = { 6, 454, 84, 22 };
constexpr Box CHIP_RIGHT = { 390, 454, 84, 22 };
constexpr Box CHIP_DETAILS = { 346, 434, 116, 32 };     // inside the details screen's bottom bar

inline bool inBox(const Box& b, int x, int y, int slop = 10) {
  return x >= b.x - slop && x < b.x + b.w + slop && y >= b.y - slop && y < b.y + b.h + slop;
}

void drawChip(LGFX_Sprite& g, const Box& b, const char* text);

// The next 24 hours. `page` 0 shows hours 1 to 12, page 1 shows 13 to 24.
void drawHourly(LGFX_Sprite& g, const Weather& w, int page, uint32_t nowMs);

void drawPrinter(LGFX_Sprite& g, const PrinterState& p, uint32_t nowMs);

// Everything known about one aircraft.
void drawAircraftFull(LGFX_Sprite& g, const Aircraft& a, const Route& route, float homeLat, float homeLon,
                      int32_t lostForS, uint32_t nowMs);

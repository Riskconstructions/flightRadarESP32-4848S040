#pragma once
#include "ui_extra.h"

// The "Display and printer" settings screen. Call these only from loop().

// The button drawn on the Settings menu that opens it.
constexpr Box OPTIONS_CHIP = { 14, 346, 452, 44 };

void optionsOpen();
bool optionsTap(int x, int y);        // false when the screen should close
void drawOptions(LGFX_Sprite& g);

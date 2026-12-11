// Text that always stays on the screen.
//
// Every string on the e-paper goes through fitText(). It measures the string in the
// first font, and if it is too wide for the space it steps down through the other
// fonts given. If even the last font is too wide, it trims the end and adds "..".
// It also keeps the text inside the canvas edges, whatever the datum, and counts
// every shrink, trim and vertical overflow so tests can check a whole screen.
#pragma once

#include <M5Unified.h>

#include <initializer_list>

namespace cik {

using FontList = std::initializer_list<const lgfx::IFont*>;

// Draws s at (x, y) with the canvas's current text datum, at most maxW pixels wide
// (and never past the canvas edges). Returns the width drawn.
int fitText(M5Canvas& c, const String& s, int x, int y, int maxW, FontList fonts);

// Same, with one font: the text is only trimmed if needed.
int fitText(M5Canvas& c, const String& s, int x, int y, int maxW, const lgfx::IFont* font);

// Counters since the last resetTextReport(): how many strings needed a smaller
// font, how many had to be trimmed, and how many crossed the top or bottom edge.
struct TextReport {
  uint16_t drawn = 0, shrunk = 0, trimmed = 0, offscreen = 0;
};
const TextReport& textReport();
void resetTextReport();

// The width fit is always on (it costs one textWidth() per font tried). The check
// against the top and bottom edges draws test sprites, so it only runs when turned
// on here: in layout tests, not on every scheduled wake-up.
void setTextChecks(bool on);

}  // namespace cik

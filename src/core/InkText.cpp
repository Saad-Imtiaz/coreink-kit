#include "InkText.h"

namespace cik {
namespace {

TextReport gReport;
bool gChecks = false;

// Horizontal space available at x for the canvas's datum, inside the canvas.
int roomAt(M5Canvas& c, int x, int maxW) {
  const int w = c.width();
  int room;
  switch (c.getTextDatum() & 3) {
    case 1: room = 2 * min(x, w - x); break;  // centre
    case 2: room = x; break;                  // right
    default: room = w - x; break;             // left
  }
  return max(0, min(maxW, room));
}

// The rows a font really inks, relative to a top-datum y, found once per font by
// drawing tall and deep sample glyphs into a scratch sprite. fontHeight() alone
// includes line spacing, so it would flag text that in fact fits.
struct InkRows {
  const lgfx::IFont* font;
  int8_t top, bottom;  // first and last inked row
};
InkRows gRows[12];
int gRowCount = 0;

InkRows inkRows(M5Canvas& c) {
  const lgfx::IFont* f = c.getFont();
  for (int i = 0; i < gRowCount; ++i)
    if (gRows[i].font == f) return gRows[i];
  InkRows r{f, 0, static_cast<int8_t>(c.fontHeight() - 1)};
  M5Canvas s;
  s.setColorDepth(1);
  const int h = c.fontHeight() + 8;
  if (s.createSprite(120, h)) {
    s.fillScreen(0);
    s.setFont(f);
    s.setTextColor(1);
    s.setTextDatum(top_left);
    s.drawString("HMbdfghjklpqy|", 0, 4);
    int top = -1, bottom = -1;
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < 120; ++x)
        if (s.readPixel(x, y)) {
          if (top < 0) top = y;
          bottom = y;
          break;
        }
    if (top >= 0) {
      r.top = static_cast<int8_t>(top - 4);
      r.bottom = static_cast<int8_t>(bottom - 4);
    }
    s.deleteSprite();
  }
  if (gRowCount < 12) gRows[gRowCount++] = r;
  return r;
}

// Inked rows of this exact string, relative to a top-datum y (-1, -1 if blank).
void stringRows(M5Canvas& c, const String& str, int& top, int& bottom) {
  top = bottom = -1;
  const int w = min(static_cast<int>(c.textWidth(str)) + 2, 400);
  const int h = c.fontHeight() + 8;
  M5Canvas s;
  s.setColorDepth(1);
  if (!s.createSprite(w, h)) return;
  s.fillScreen(0);
  s.setFont(c.getFont());
  s.setTextColor(1);
  s.setTextDatum(top_left);
  s.drawString(str, 0, 4);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x)
      if (s.readPixel(x, y)) {
        if (top < 0) top = y - 4;
        bottom = y - 4;
        break;
      }
  s.deleteSprite();
}

// True if the text drawn at y (current font and datum) stays inside the canvas.
// The font's worst case (tall capitals, descenders) is checked first; only if that
// would cross an edge is the string itself measured.
bool fitsVertically(M5Canvas& c, int y, const String& str) {
  if (!gChecks) return true;
  InkRows r = inkRows(c);
  const int h = c.fontHeight();
  const int d = c.getTextDatum();
  int top;  // y of the datum's top edge
  if (d & 16) top = y - h;          // baseline datums: assume the worst case
  else if ((d & 12) == 4) top = y - h / 2;  // middle
  else if ((d & 12) == 8) top = y - h;      // bottom
  else top = y;
  if (top + r.top >= 0 && top + r.bottom < c.height()) return true;
  int t, b;
  stringRows(c, str, t, b);
  return t < 0 || (top + t >= 0 && top + b < c.height());
}

}  // namespace

int fitText(M5Canvas& c, const String& s, int x, int y, int maxW, FontList fonts) {
  ++gReport.drawn;
  const int room = roomAt(c, x, maxW);
  const lgfx::IFont* last = nullptr;
  bool first = true;
  for (const lgfx::IFont* f : fonts) {
    c.setFont(f);
    last = f;
    if (c.textWidth(s) <= room) {
      if (!first) ++gReport.shrunk;
      if (!fitsVertically(c, y, s)) {
        ++gReport.offscreen;
        Serial.printf("[text] \"%s\" crosses the top or bottom edge at y %d\n", s.c_str(), y);
      }
      return c.drawString(s, x, y);
    }
    first = false;
  }
  if (!last) return 0;

  // Even the smallest font is too wide: trim and mark it.
  ++gReport.trimmed;
  if (fonts.size() > 1) ++gReport.shrunk;
  String t = s;
  while (t.length() > 0 && c.textWidth(t + "..") > room) t.remove(t.length() - 1);
  t.trim();
  t += "..";
  Serial.printf("[text] trimmed \"%s\" to %d px\n", s.c_str(), room);
  if (!fitsVertically(c, y, t)) {
    ++gReport.offscreen;
    Serial.printf("[text] \"%s\" crosses the top or bottom edge at y %d\n", s.c_str(), y);
  }
  return c.drawString(t, x, y);
}

int fitText(M5Canvas& c, const String& s, int x, int y, int maxW, const lgfx::IFont* font) {
  return fitText(c, s, x, y, maxW, FontList{font});
}

const TextReport& textReport() { return gReport; }
void resetTextReport() { gReport = TextReport{}; }
void setTextChecks(bool on) { gChecks = on; }

}  // namespace cik

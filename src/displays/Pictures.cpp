#include "Pictures.h"

#include "Gc9a01.h"
#include "loriini/display/fonts/FreeSans9pt7b.h"
#include "loriini/display/fonts/FreeSansBold9pt7b.h"
#include "loriini/display/fonts/FreeSansBold12pt7b.h"
#include "loriini/display/fonts/FreeSansBold18pt7b.h"

#define COLOR_BLACK  0x0000
#define COLOR_WHITE  0xFFFF
#define COLOR_GREY   0xAD55
#define COLOR_RED    0xF800
#define COLOR_GREEN  0x07E0
#define COLOR_BLUE   0x001F
#define COLOR_CYAN   0x5F1F

#define TEXT_MARGIN 6   // Free at each end of a line

// How wide the round display is over a line of text, centered on y
static int16_t widthAt(int16_t y, int16_t lineHeight) {
  const int16_t r = DISPLAY_SIZE / 2;
  const int16_t d = abs(y - r) + lineHeight / 2;
  return d >= r ? 0 : 2 * (int16_t)sqrtf(r * r - d * d) - 2 * TEXT_MARGIN;
}

static uint16_t textWidth(Arduino_GFX &gfx, const char *text, const GFXfont *font) {
  int16_t x, y;
  uint16_t w, h;
  gfx.setFont(font);
  gfx.getTextBounds(text, 0, 0, &x, &y, &w, &h);
  return w;
}

// Centered on y by the height of a capital letter, so lines sit evenly whatever letters they have
static void drawLine(Arduino_GFX &gfx, const char *text, int16_t y, const GFXfont *font, uint16_t color) {
  int16_t left, top;
  uint16_t w, h;
  gfx.setFont(font);
  gfx.getTextBounds("H", 0, 0, &left, &top, &w, &h);
  const int16_t baseline = y + h / 2;
  gfx.getTextBounds(text, 0, 0, &left, &top, &w, &h);
  gfx.setTextColor(color);
  gfx.setCursor((DISPLAY_SIZE - (int16_t)w) / 2 - left, baseline);
  gfx.print(text);
}

// The largest font it fits in, or two lines when it's too long for the smallest one. The fonts only have
// ASCII, so any other character (a network name may have them) shows as ?
static void drawFitted(Arduino_GFX &gfx, const char *text, int16_t y, uint16_t color) {
  char line[65];
  size_t n = 0;
  for (const char *c = text; *c && n < sizeof(line) - 1; c++) {
    if ((*c & 0xC0) == 0x80) continue;   // The rest of a UTF-8 character
    line[n++] = *c >= 0x20 && *c < 0x7F ? *c : '?';
  }
  line[n] = '\0';

  if (textWidth(gfx, line, &FreeSansBold12pt7b) <= widthAt(y, 24)) {
    drawLine(gfx, line, y, &FreeSansBold12pt7b, color);
  } else if (textWidth(gfx, line, &FreeSansBold9pt7b) <= widthAt(y, 18)) {
    drawLine(gfx, line, y, &FreeSansBold9pt7b, color);
  } else {
    char first[sizeof(line)];
    strlcpy(first, line, (n + 1) / 2 + 1);
    drawLine(gfx, first, y - 10, &FreeSansBold9pt7b, color);
    drawLine(gfx, line + (n + 1) / 2, y + 10, &FreeSansBold9pt7b, color);
  }
}

void PICTURE_drawNetwork(Arduino_GFX &gfx, const network_info_t &network, bool setupMode) {
  gfx.setTextWrap(false);
  gfx.fillScreen(COLOR_BLACK);
  if (setupMode) {
    drawLine(gfx, "Join WiFi", 42, &FreeSans9pt7b, COLOR_GREY);
    drawFitted(gfx, network.ssid, 70, COLOR_WHITE);
    drawLine(gfx, "Password", 104, &FreeSans9pt7b, COLOR_GREY);
    drawFitted(gfx, network.password, 130, COLOR_WHITE);
    drawLine(gfx, "then open", 164, &FreeSans9pt7b, COLOR_GREY);
    drawFitted(gfx, network.ip, 190, COLOR_CYAN);
  } else {
    drawLine(gfx, "WiFi", 58, &FreeSans9pt7b, COLOR_GREY);
    drawFitted(gfx, network.ssid, 98, COLOR_WHITE);
    drawFitted(gfx, network.ip, 146, COLOR_CYAN);
  }
}

void PICTURE_drawTest(Arduino_GFX &gfx, const char *name) {
  gfx.setTextWrap(false);
  gfx.fillScreen(COLOR_BLACK);
  gfx.drawCircle(DISPLAY_SIZE / 2, DISPLAY_SIZE / 2, DISPLAY_SIZE / 2 - 1, COLOR_GREY);   // Cut off if off center
  gfx.fillTriangle(120, 42, 104, 66, 136, 66, COLOR_WHITE);
  drawLine(gfx, name, 104, &FreeSansBold18pt7b, COLOR_WHITE);

  static const struct { const char *name; uint16_t color; } BARS[] = {
    { "R", COLOR_RED }, { "G", COLOR_GREEN }, { "B", COLOR_BLUE }
  };
  for (uint8_t i = 0; i < 3; i++) {
    const int16_t x = 54 + i * 44;
    gfx.fillRect(x, 140, 44, 36, BARS[i].color);
    gfx.setFont(&FreeSansBold12pt7b);
    gfx.setTextColor(i == 1 ? COLOR_BLACK : COLOR_WHITE);
    gfx.setCursor(x + 14, 166);
    gfx.print(BARS[i].name);
  }
}

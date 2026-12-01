#include <Arduino.h>
#include <Debug.h>
#include <SPI.h>
#include <TFT_eSPI.h>

#include "Screen.h"

namespace
{
  TFT_eSPI tft = TFT_eSPI();

  template <typename T>
  inline void writeStringToScreen(T string, int32_t x, int32_t y, uint8_t size, const char* widest = nullptr)
  {
    tft.setTextPadding(widest ? tft.textWidth(widest, size) : 0); // measure in the same font that is drawn
    tft.drawString(string, x, y, size);
    tft.setTextPadding(0);
  }

  constexpr uint16_t BG = TFT_BLUE;
  constexpr uint16_t FG = TFT_WHITE;

  // Draws text centered at (x, y), cut to maxW with "..", and clears the rest of maxW.
  void writeFitted(const char* text, int32_t x, int32_t y, uint8_t font, int16_t maxW)
  {
    char buf[64];
    strlcpy(buf, text, sizeof(buf));
    size_t len = strlen(buf);
    while (len > 2 && tft.textWidth(buf, font) > maxW)
    {
      len--;
      buf[len - 2] = '.';
      buf[len - 1] = '.';
      buf[len] = '\0';
    }
    tft.setTextPadding(maxW);
    tft.drawString(buf, x, y, font);
    tft.setTextPadding(0);
  }
}

namespace Screen
{
  bool setup(void)
  {
    // screen setup
    tft.init();
    DEBUG_PRINTLN("Init completed.");
    tft.setRotation(0);
    tft.fillScreen(TFT_BLACK);

    // circular blue background
    tft.fillCircle(120, 120, 110, TFT_BLUE);
    // set text color, background
    tft.setTextColor(TFT_WHITE, TFT_BLUE);
    // set text datum(anchor point) to middle center
    tft.setTextDatum(MC_DATUM);

    // Handle Touch Reset Pin first to wake up the controller
    pinMode(TP_RST, OUTPUT);
    digitalWrite(TP_RST, LOW);
    delay(10);
    digitalWrite(TP_RST, HIGH); // Pull high to take it out of reset
    delay(50);

    pinMode(TP_INT, INPUT_PULLUP);

    return true;
  }

  void writeSteps(uint32_t steps) {
    writeStringToScreen("Steps", 75, 120, 2);
    writeStringToScreen(String(steps), 75, 140, 4);
  }

  void writeBPM(uint16_t bpm) {
    writeStringToScreen("<3 rate", 170, 120, 2); 
    writeStringToScreen(bpm > 0 ? String(bpm) : "--", 170, 140, 4, "888");
  }

  void writeBattery(int battery) {
    writeStringToScreen("Battery", 120, 160, 2);
    writeStringToScreen(String(battery) + "%", 120, 180, 4);
  }

  void writeTime(String& time) {
    writeStringToScreen(time, 120, 80, 4);
  }
  
  void writeTime(const char* time) {
    writeStringToScreen(time, 120, 80, 4);
  }

  void clear()
  {
    tft.fillCircle(120, 120, 110, BG);
  }

  void writeTitle(const char* text)
  {
    writeFitted(text, 120, 42, 4, 116);
  }

  void writeMessage(const char* text)
  {
    // padded so a shorter message fully covers a longer one
    writeFitted(text, 120, 120, 4, 180);
  }

  void writeListRow(int16_t row, const char* text)
  {
    int16_t top = LIST_TOP + row * LIST_ROW_H;
    tft.drawRect(LIST_LEFT - 2, top - 2, LIST_RIGHT - LIST_LEFT + 4, LIST_ROW_H + 4, FG);
    tft.fillRect(LIST_LEFT, top, LIST_RIGHT - LIST_LEFT, LIST_ROW_H, BG);
    if (text) writeFitted(text, 120, top + LIST_ROW_H / 2, 4, LIST_RIGHT - LIST_LEFT);
  }

  int rowHitTest(int16_t x, int16_t y) {
    if (x < LIST_LEFT || x >= LIST_RIGHT) return -1;
    if (y < LIST_TOP) return -1;
    int row = (y - LIST_TOP) / LIST_ROW_H;
    if (row >= LIST_ROWS) return -1;
    return row;
  }

  void writePageIndicator(int page, int count)
  {
    constexpr int16_t y = 204, spacing = 12;
    tft.fillRect(60, y - 4, 120, 9, BG);
    if (count <= 1) return;
    if (count > 10)
    {
      writeStringToScreen(String(page + 1) + "/" + String(count), 120, y, 2);
      return;
    }
    int16_t x = 120 - (count - 1) * spacing / 2;
    for (int i = 0; i < count; i++, x += spacing)
    {
      if (i == page) tft.fillCircle(x, y, 3, FG);
      else tft.drawCircle(x, y, 3, FG);
    }
  }

  void writeSiteName(const char* name)
  {
    writeFitted(name, 120, 55, 4, 150);
  }

  void writeCode(const char* code)
  {
    constexpr int16_t maxW = 190;
    if (!code)
    {
      tft.fillRect(120 - maxW / 2, 96, maxW, 48, BG);
      return;
    }
    // largest 7-segment font that fits, falling back to font 4 for long codes
    uint8_t font = tft.textWidth(code, 7) <= maxW ? 7 : tft.textWidth(code, 6) <= maxW ? 6 : 4;
    tft.setTextPadding(maxW);
    tft.drawString(code, 120, 120, font);
    tft.setTextPadding(0);
  }

  void writeCountdown(uint32_t remaining, uint32_t period)
  {
    constexpr int16_t x = 60, y = 162, w = 120, h = 6;
    int16_t filled = period ? w * remaining / period : 0;
    uint16_t color = remaining <= 5 ? TFT_RED : FG;
    tft.fillRect(x, y, filled, h, color);
    tft.fillRect(x + filled, y, w - filled, h, TFT_NAVY);
    writeStringToScreen(String(remaining) + "s", 120, 185, 2, "88s");
  }
}

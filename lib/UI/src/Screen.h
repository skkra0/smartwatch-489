#pragma once
#include <Arduino.h>

namespace Screen
{
    constexpr int16_t LIST_ROWS = 4;
    constexpr int16_t LIST_TOP = 66;
    constexpr int16_t LIST_ROW_H = 30;
    constexpr int16_t LIST_LEFT = 36;
    constexpr int16_t LIST_RIGHT = 204;

    bool setup(void);
    void clear();

    // home
    void writeSteps(uint32_t steps);
    void writeBPM(uint16_t bpm);
    void writeBattery(int battery);
    void writeTime(String& time);
    void writeTime(const char* time);

    // sites list
    void writeTitle(const char* text);
    void writeMessage(const char* text);
    void writeListRow(int16_t row, const char* text); // nullptr clears the row
    int rowHitTest(int16_t x, int16_t y);
    void writePageIndicator(int page, int count);

    // code
    void writeSiteName(const char* name);
    void writeCode(const char* code); // nullptr clears the code
    void writeCountdown(uint32_t remaining, uint32_t period);
}

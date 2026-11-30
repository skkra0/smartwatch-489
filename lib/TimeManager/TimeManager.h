#pragma once
#include <Arduino.h>
#include <time.h>

namespace TimeManager
{
    // attempts wifi sync from saved credentials
    // depends on FlashAccess to read credentials
    bool setup();

    // Set the clock. utc is Unix seconds; offsetMinutes is the current UTC offset (DST included).
    // Safe to call from the BLE task.
    void setTime(time_t utc, int16_t offsetMinutes);
    void setTime(time_t utc); // use current offset

    bool isTimeSet();
    // Returns true once after each setTime() and once per minute rollover,
    // so the UI knows to redraw the clock. Call from one place only.
    bool consumeTimeChanged();

    // Microseconds until the next minute boundary, for a light-sleep timer wakeup.
    uint64_t microsUntilNextMinute();
    uint64_t microsUntilNextSecond();

    String getTimeString(void);
    String getDateString(void);
}

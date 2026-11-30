#pragma once
#include <cstdint>

namespace Touch
{
    enum class Gesture : uint8_t { None, SwipeUp, SwipeDown, SwipeLeft, SwipeRight, Tap, DoubleTap, LongPress };

    struct Event
    {
        Gesture gesture = Gesture::None;
        int16_t x = 0;
        int16_t y = 0;
    };

    bool setup(void);

    // True once per gesture, with the gesture and where it happened.
    bool poll(Event& event);
}

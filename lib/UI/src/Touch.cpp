#include <CST816S.h>
#include <Debug.h>
#include <Wire.h>
#include <esp_sleep.h>
#include "Touch.h"

namespace
{
  CST816S touch(TP_SDA, TP_SCL, TP_RST, TP_INT);

  enum { EVENT_DOWN = 0, EVENT_UP = 1, EVENT_CONTACT = 2 };

  // the chip reports taps as a plain down/up with no gesture
  constexpr int16_t TAP_SLOP = 15;

  bool touching = false;
  bool gestureSent = false; // at most one event per touch
  int16_t startX = 0;
  int16_t startY = 0;

  Touch::Gesture toGesture(uint8_t id)
  {
    switch (id)
    {
      case SWIPE_UP: return Touch::Gesture::SwipeUp;
      case SWIPE_DOWN: return Touch::Gesture::SwipeDown;
      case SWIPE_LEFT: return Touch::Gesture::SwipeLeft;
      case SWIPE_RIGHT: return Touch::Gesture::SwipeRight;
      case SINGLE_CLICK: return Touch::Gesture::Tap;
      case DOUBLE_CLICK: return Touch::Gesture::DoubleTap;
      case LONG_PRESS: return Touch::Gesture::LongPress;
      default: return Touch::Gesture::None;
    }
  }
}

namespace Touch
{
  bool setup(void)
  {
    touch.begin();
    
    // test i2c connection
    Wire.beginTransmission(CST816S_ADDRESS);
    uint8_t err = Wire.endTransmission();
    if (err) {
      DEBUG_PRINT("CST816S not responding on i2c, err = ");
      DEBUG_PRINTLN(err);
      return false;
    }

    // wake from light sleep on touch (INT pulses low)
    gpio_wakeup_enable((gpio_num_t)TP_INT, GPIO_INTR_LOW_LEVEL);
    esp_sleep_enable_gpio_wakeup();
    return true;
  }

  bool poll(Event& event)
  {
    if (!touch.available()) return false;
    const data_struct& d = touch.data;

    if (!touching)
    {
      touching = true;
      gestureSent = false;
      startX = d.x;
      startY = d.y;
    }

    bool emit = false;
    if (d.gestureID != NONE && !gestureSent)
    {
      event.gesture = toGesture(d.gestureID);
      emit = event.gesture != Gesture::None;
      gestureSent = true;
    }
    else if (d.event == EVENT_UP && !gestureSent
             && abs(d.x - startX) <= TAP_SLOP && abs(d.y - startY) <= TAP_SLOP)
    {
      event.gesture = Gesture::Tap;
      emit = true;
    }

    if (d.event == EVENT_UP) touching = false;
    event.x = startX;
    event.y = startY;
    return emit;
  }
}

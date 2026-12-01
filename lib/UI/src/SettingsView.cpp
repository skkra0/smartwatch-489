#include <BLE.h>
#include "Screen.h"
#include "SettingsView.h"

namespace UI {
  void SettingsView::onTouch(const Touch::Event& e)
    {
        switch (e.gesture)
        {
        case Touch::Gesture::SwipeUp:
        case Touch::Gesture::SwipeDown:
          showHome();
          break;
        case Touch::Gesture::Tap:
        {
            int index = hitTest(e.x, e.y);
            if (index == 0) {
              showSync();
            }
            break;
        }
        default: break;
        }
    }
  void SettingsView::enter() {
    Screen::clear();
    Screen::writeTitle("Settings");
    Screen::writeListRow(0, "Sync mode");
  }

  void SettingsView::tick() {
  }

  int SettingsView::hitTest(int16_t x, int16_t y) {
    return Screen::rowHitTest(x, y) == 0 ? 0 : -1;
  }
}

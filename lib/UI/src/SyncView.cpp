#include <BLE.h>
#include "Screen.h"
#include "SyncView.h"

namespace
{
    // below the status message, which is drawn centered at y = 120
    constexpr int16_t DONE_ROW = 3;
}

namespace UI {
  void SyncView::enter() {
    // depends on FlashAccess, Sites
    BLE::start();
    Screen::clear();
    Screen::writeTitle("Sync mode");
    lastConnected = BLE::isConnected();
    writeStatus();
    Screen::writeListRow(DONE_ROW, "Done");
  }

  void SyncView::writeStatus() {
    Screen::writeMessage(lastConnected ? " Connected " : "Advertising");
  }

  SyncView::Button SyncView::hitTest(int16_t x, int16_t y) {
    int row = Screen::rowHitTest(x, y);
    if (row == DONE_ROW) {
      return Button::Done;
    }
    return Button::None;
  }

  void SyncView::onTouch(const Touch::Event& e) {
    if (e.gesture == Touch::Gesture::Tap) {
      if (hitTest(e.x, e.y) == Button::Done) {
        BLE::end();
        showSettings();
      }
    }
  }

  void SyncView::tick() {
    bool connected = BLE::isConnected();
    if (connected != lastConnected) {
      lastConnected = connected;
      writeStatus();
    }
  }
}

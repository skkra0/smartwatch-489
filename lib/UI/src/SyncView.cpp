#include <BLE.h>
#include "Screen.h"
#include "SyncView.h"

namespace
{
    // rows 1 and 2 are left empty: the status message / pin is drawn over them
    constexpr int16_t TOP_ROW = 0;    // "Forget devices"
    constexpr int16_t BOTTOM_ROW = 3; // "Done", or "Confirm" while pairing
}

namespace UI {
  void SyncView::enter() {
    // depends on FlashAccess, Sites
    BLE::start();
    drawStatus();
  }

  void SyncView::drawStatus() {
    confirming = false;
    Screen::clear();
    Screen::writeTitle("Sync mode");
    Screen::writeListRow(TOP_ROW, "Forget devices");
    lastConnected = BLE::isConnected();
    writeStatus();
    Screen::writeListRow(BOTTOM_ROW, "Done");
  }

  // Numeric comparison: the laptop shows the same pin. If they match, nobody
  // is sitting in the middle of the connection.
  void SyncView::drawPairing(uint32_t pin) {
    confirming = true;
    char text[8];
    snprintf(text, sizeof(text), "%06u", (unsigned)pin);
    Screen::clear();
    Screen::writeTitle("Pair?");
    Screen::writeCode(text);
    Screen::writeListRow(BOTTOM_ROW, "Confirm");
  }

  void SyncView::writeStatus() {
    Screen::writeMessage(lastConnected ? "Connected" : "Advertising");
  }

  SyncView::Button SyncView::hitTest(int16_t x, int16_t y) {
    int row = Screen::rowHitTest(x, y);
    if (confirming) {
      return row == BOTTOM_ROW ? Button::Confirm : Button::None;
    }
    if (row == TOP_ROW) return Button::Forget;
    if (row == BOTTOM_ROW) return Button::Done;
    return Button::None;
  }

  void SyncView::onTouch(const Touch::Event& e) {
    // swiping away from the pin rejects the pairing
    if (confirming && e.gesture == Touch::Gesture::SwipeRight) {
      BLE::answerPairing(false);
      drawStatus();
      return;
    }
    if (e.gesture != Touch::Gesture::Tap) return;

    switch (hitTest(e.x, e.y)) {
      case Button::Confirm:
        BLE::answerPairing(true);
        drawStatus();
        break;
      case Button::Forget:
        Screen::writeMessage(BLE::forgetDevices() ? "Forgot all" : "Forget failed");
        break;
      case Button::Done:
        BLE::end();
        showSettings();
        break;
      default: break;
    }
  }

  void SyncView::tick() {
    uint32_t pin;
    bool pending = BLE::pendingPairing(pin);
    if (pending && !confirming) {
      drawPairing(pin);
      return;
    }
    // the laptop cancelled, timed out or disconnected
    if (!pending && confirming) {
      drawStatus();
      return;
    }

    bool connected = BLE::isConnected();
    if (!confirming && connected != lastConnected) {
      lastConnected = connected;
      writeStatus();
    }
  }
}

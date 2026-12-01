#pragma once
#include <cstdint>
#include <sys/time.h>
#include "View.h"

namespace UI
{
    // bluetooth sync screen: radio is on while this view is current
    class SyncView : public View
    {
    private:
        enum Button {
          None,
          Forget,
          Confirm,
          Done,
          Extend,
        };
        time_t endAt;
        bool lastConnected = false;
        // showing a pairing pin for the user to confirm
        bool confirming = false;
        Button hitTest(int16_t x, int16_t y);
        void drawStatus();
        void drawPairing(uint32_t pin);
        void writeStatus();
    public:
        void enter() override;
        void onTouch(const Touch::Event& e) override;
        void tick() override;
        // the radio needs the CPU awake to advertise and serve writes
        bool allowsSleep() const override { return false; }
    };
}

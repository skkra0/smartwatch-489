#pragma once
#include <cstdint>
#include "View.h"

namespace UI
{
    // Time, steps, heart rate, battery.
    class HomeView : public View
    {
    public:
        void enter() override;
        void onTouch(const Touch::Event& e) override;
        void tick() override;

    private:
        bool forceRedraw = true;
        uint32_t steps = 0;
        uint16_t bpm = 0;
        int battery = 0;
    };
}

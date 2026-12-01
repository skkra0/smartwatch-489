#pragma once
#include <cstdint>
#include "View.h"

namespace UI
{
    // settings (for now, just bluetooth enable)
    class SettingsView : public View
    {
    private:
        int hitTest(int16_t x, int16_t y);
    public:
        void enter() override;
        void onTouch(const Touch::Event& e) override;
        void tick() override;
    };
}

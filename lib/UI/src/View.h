#pragma once
#include <cstddef>
#include "Touch.h"

namespace UI
{
    class View
    {
    public:
        virtual ~View() = default;
        // Full redraw when the view becomes current.
        virtual void enter() = 0;
        virtual void onTouch(const Touch::Event& e) = 0;
        // Partial redraw of anything that changed.
        virtual void tick() = 0;
        virtual bool needsSecondUpdates() const { return false; }
        // false keeps the main loop from light-sleeping while this view is current
        virtual bool allowsSleep() const { return true; }
    };

    // Switch the current view. Defined in UI.cpp.
    void showHome();
    void showSites();
    void showCode(size_t siteIndex);
    void showSettings();
    void showSync();
}

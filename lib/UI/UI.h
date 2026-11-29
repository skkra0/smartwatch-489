#pragma once
#include <cstdint>
#include <Touch.h>

//   Home --swipe left--> Sites --tap row--> Code
//   Home <-swipe right-- Sites <-swipe right or 60 s timeout-- Code
//   Sites: swipe up/down pages through the list
namespace UI
{
    // Call after Screen::setup() and Sites::setup()
    void setup();

    void handleTouch(const Touch::Event& event);

    // Redraws anything that changed this tick
    void tick();

    // Call when the sites list changes
    void onSitesChanged();

    // How long the main loop may light-sleep before the screen next needs a
    // redraw: the next second on the code screen, otherwise the next minute
    uint64_t microsUntilNextUpdate();
}

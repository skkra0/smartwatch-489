#include <Sensors/Accel.h>
#include <Sensors/Heart.h>
#include <TimeManager.h>

#include "HomeView.h"
#include "Screen.h"

namespace UI
{
    void HomeView::enter()
    {
        Screen::clear();
        forceRedraw = true;
        tick();
    }

    void HomeView::onTouch(const Touch::Event& e)
    {
        switch (e.gesture) {
            case Touch::Gesture::SwipeLeft: showSites(); break;
            case Touch::Gesture::SwipeUp:
            case Touch::Gesture::SwipeDown:
                showSettings();
                break;
            default: break;
        }
    }

    void HomeView::tick()
    {
        // consumeTimeChanged() must run every tick so the minute tracking stays current.
        if (TimeManager::consumeTimeChanged() || forceRedraw)
        {
            Screen::writeTime(TimeManager::getTimeString().c_str());
        }

        uint32_t newSteps = Accel::getSteps();
        if (newSteps != steps || forceRedraw)
        {
            steps = newSteps;
            Screen::writeSteps(steps);
        }

        uint16_t newBPM = Heart::getBPM();
        if (newBPM != bpm || forceRedraw)
        {
            bpm = newBPM;
            Screen::writeBPM(bpm);
        }

        // int newBattery = BatteryMonitor::getPercentage();
        int newBattery = 0;
        if (newBattery != battery || forceRedraw)
        {
            battery = newBattery;
            Screen::writeBattery(battery);
        }

        forceRedraw = false;
    }
}

#include <Arduino.h>
#include <Debug.h>
#include <Sensors/Accel.h>
#include <Sensors/Heart.h>
#include <TOTP/Sites.h>
#include <TimeManager.h>
#include <time.h>

#include <UI.h>
#include "Screen.h"
#include "Touch.h"

namespace
{
    using Touch::Event;
    using Touch::Gesture;

    constexpr uint32_t CODE_TIMEOUT_MS = 60000;

    class View
    {
    public:
        virtual ~View() {}
        // Full redraw when the view becomes current.
        virtual void enter() = 0;
        virtual void onTouch(const Event& e) = 0;
        // Partial redraw of anything that changed.
        virtual void tick() = 0;
        virtual bool needsSecondUpdates() const { return false; }
    };

    View* current = nullptr;

    void navigate(View* next)
    {
        current = next;
        current->enter();
    }

    // ---- Home: time, steps, heart rate, battery ----

    class HomeView : public View
    {
    public:
        void enter() override
        {
            Screen::clear();
            forceRedraw = true;
            tick();
        }

        void onTouch(const Event& e) override;

        void tick() override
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

    private:
        bool forceRedraw = true;
        uint32_t steps = 0;
        uint16_t bpm = 0;
        int battery = 0;
    } home;

    // ---- Sites: paged list of TOTP sites ----

    class SitesView : public View
    {
    public:
        void enter() override
        {
            Screen::clear();
            Screen::writeTitle("Sites");
            if (Sites::count() == 0)
            {
                Screen::writeMessage("No sites");
                return;
            }
            if (page >= pageCount()) page = pageCount() - 1;
            drawPage();
        }

        void onTouch(const Event& e) override;
        void tick() override {}

    private:
        int page = 0;

        int pageCount() const
        {
            return (Sites::count() + Screen::LIST_ROWS - 1) / Screen::LIST_ROWS;
        }

        void drawPage()
        {
            for (int16_t row = 0; row < Screen::LIST_ROWS; row++)
            {
                size_t index = page * Screen::LIST_ROWS + row;
                Screen::writeListRow(row, index < Sites::count() ? Sites::label(Sites::get(index)) : nullptr);
            }
            Screen::writePageIndicator(page, pageCount());
        }

        void changePage(int delta)
        {
            int next = page + delta;
            if (next < 0 || next >= pageCount()) return;
            page = next;
            drawPage();
        }

        // Index of the site under (x, y), or -1.
        int hitTest(int16_t x, int16_t y) const
        {
            if (x < Screen::LIST_LEFT || x >= Screen::LIST_RIGHT) return -1;
            if (y < Screen::LIST_TOP) return -1;
            int row = (y - Screen::LIST_TOP) / Screen::LIST_ROW_H;
            if (row >= Screen::LIST_ROWS) return -1;
            size_t index = page * Screen::LIST_ROWS + row;
            return index < Sites::count() ? (int)index : -1;
        }
    } sites;

    // ---- Code: TOTP code and countdown for one site ----

    class CodeView : public View
    {
    public:
        void open(size_t index)
        {
            siteIndex = index;
            const Site& site = Sites::get(index);
            strlcpy(issuer, site.issuer, sizeof(issuer));
            strlcpy(account, site.account, sizeof(account));
            navigate(this);
        }

        // indices shift when sites are added or removed, so find ours again
        void onSitesChanged()
        {
            int index = Sites::indexOf(issuer, account);
            if (index < 0)
            {
                navigate(&sites);
                return;
            }
            siteIndex = index;
            lastCounter = UINT64_MAX;
        }

        void enter() override
        {
            Screen::clear();
            Screen::writeSiteName(Sites::label(Sites::get(siteIndex)));
            enteredMs = millis();
            lastCounter = UINT64_MAX;
            lastRemaining = UINT32_MAX;
            showingSyncMessage = false;
            tick();
        }

        void onTouch(const Event& e) override
        {
            if (e.gesture == Gesture::SwipeRight) navigate(&sites);
        }

        void tick() override
        {
            if (millis() - enteredMs > CODE_TIMEOUT_MS)
            {
                navigate(&sites);
                return;
            }

            // An unsynced clock gives valid-looking but wrong codes, so don't show any.
            if (!TimeManager::isTimeSet())
            {
                if (!showingSyncMessage)
                {
                    Screen::writeCode(nullptr);
                    Screen::writeMessage("Sync time");
                    showingSyncMessage = true;
                }
                return;
            }
            // The padded code digits fully cover the "Sync time" message.
            showingSyncMessage = false;

            const Site& site = Sites::get(siteIndex);
            time_t now = time(nullptr);

            uint64_t counter = (uint64_t)now / site.period;
            if (counter != lastCounter)
            {
                uint32_t code;
                char text[12];
                if (Sites::code(site, now, code))
                {
                    snprintf(text, sizeof(text), "%0*u", site.digits, (unsigned)code);
                }
                else
                {
                    snprintf(text, sizeof(text), "------");
                }
                Screen::writeCode(text);
                lastCounter = counter;
            }

            uint32_t remaining = site.period - now % site.period;
            if (remaining != lastRemaining)
            {
                Screen::writeCountdown(remaining, site.period);
                lastRemaining = remaining;
            }
        }

        bool needsSecondUpdates() const override { return true; }

    private:
        size_t siteIndex = 0;
        char issuer[sizeof(Site::issuer)] = {};
        char account[sizeof(Site::account)] = {};
        uint32_t enteredMs = 0;
        uint64_t lastCounter = UINT64_MAX;
        uint32_t lastRemaining = UINT32_MAX;
        bool showingSyncMessage = false;
    } code;

    // Transitions live here, after all views are defined.

    void HomeView::onTouch(const Event& e)
    {
        if (e.gesture == Gesture::SwipeLeft) navigate(&sites);
    }

    void SitesView::onTouch(const Event& e)
    {
        switch (e.gesture)
        {
        case Gesture::SwipeRight: navigate(&home); break;
        case Gesture::SwipeUp: changePage(+1); break;   // content moves up: show later sites
        case Gesture::SwipeDown: changePage(-1); break;
        case Gesture::Tap:
        {
            int index = hitTest(e.x, e.y);
            if (index >= 0) code.open(index);
            break;
        }
        default: break;
        }
    }
}

namespace UI
{
    void setup()
    {
        if (!Screen::setup()) { DEBUG_PRINTLN("Screen setup failed"); }
        if (!Touch::setup()) { DEBUG_PRINTLN("Touch setup failed"); }
        navigate(&home);
    }

    void tick()
    {
        Touch::Event event;
        while (Touch::poll(event)) current->onTouch(event);
        current->tick();
    }

    void onSitesChanged()
    {
        if (current == &sites) sites.enter();
        else if (current == &code) code.onSitesChanged();
    }

    uint64_t microsUntilNextUpdate()
    {
        return current->needsSecondUpdates() ? TimeManager::microsUntilNextSecond()
                                             : TimeManager::microsUntilNextMinute();
    }
}

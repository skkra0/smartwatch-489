#include <Arduino.h>
#include <TimeManager.h>
#include <time.h>

#include "CodeView.h"
#include "Screen.h"

namespace
{
    constexpr uint32_t CODE_TIMEOUT_MS = 60000;
}

namespace UI
{
    void CodeView::setSite(size_t index)
    {
        siteIndex = index;
        const Site& site = Sites::get(index);
        strlcpy(issuer, site.issuer, sizeof(issuer));
        strlcpy(account, site.account, sizeof(account));
    }

    void CodeView::onSitesChanged()
    {
        int index = Sites::indexOf(issuer, account);
        if (index < 0)
        {
            showSites();
            return;
        }
        siteIndex = index;
        lastCounter = UINT64_MAX;
    }

    void CodeView::enter()
    {
        Screen::clear();
        Screen::writeSiteName(Sites::label(Sites::get(siteIndex)));
        enteredMs = millis();
        lastCounter = UINT64_MAX;
        lastRemaining = UINT32_MAX;
        showingSyncMessage = false;
        tick();
    }

    void CodeView::onTouch(const Touch::Event& e)
    {
        if (e.gesture == Touch::Gesture::SwipeRight) showSites();
    }

    void CodeView::tick()
    {
        if (millis() - enteredMs > CODE_TIMEOUT_MS)
        {
            showSites();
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
}

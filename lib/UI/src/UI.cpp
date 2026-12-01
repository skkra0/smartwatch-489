#include <Debug.h>
#include <TimeManager.h>

#include <UI.h>
#include "CodeView.h"
#include "HomeView.h"
#include "Screen.h"
#include "SitesView.h"
#include "SettingsView.h"
#include "SyncView.h"
#include "Touch.h"

namespace
{
    UI::HomeView home;
    UI::SitesView sites;
    UI::CodeView code;
    UI::SettingsView settings;
    UI::SyncView sync_;
    UI::View* current = nullptr;

    void navigate(UI::View* next)
    {
        current = next;
        current->enter();
    }
}

namespace UI
{
    void showHome() { navigate(&home); }
    void showSites() { navigate(&sites); }
    void showSettings() { navigate(&settings); }
    void showSync() { navigate(&sync_); }
    void showCode(size_t siteIndex)
    {
        code.setSite(siteIndex);
        navigate(&code);
    }

    void setup()
    {
        if (!Screen::setup()) { DEBUG_PRINTLN("Screen setup failed"); }
        if (!Touch::setup()) { DEBUG_PRINTLN("Touch setup failed"); }
        showHome();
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

    bool allowsSleep()
    {
        return current->allowsSleep();
    }

    uint64_t microsUntilNextUpdate()
    {
        return current->needsSecondUpdates() ? TimeManager::microsUntilNextSecond()
                                             : TimeManager::microsUntilNextMinute();
    }
}

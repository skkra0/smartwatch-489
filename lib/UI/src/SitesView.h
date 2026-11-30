#pragma once
#include <cstdint>
#include "View.h"

namespace UI
{
    // Paged list of TOTP sites.
    class SitesView : public View
    {
    public:
        void enter() override;
        void onTouch(const Touch::Event& e) override;
        void tick() override {}

    private:
        int page = 0;

        int pageCount() const;
        void drawPage();
        void changePage(int delta);
        // Index of the site under (x, y), or -1.
        int hitTest(int16_t x, int16_t y) const;
    };
}

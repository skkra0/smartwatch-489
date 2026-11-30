#include <TOTP/Sites.h>

#include "SitesView.h"
#include "Screen.h"

namespace UI
{
    void SitesView::enter()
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

    void SitesView::onTouch(const Touch::Event& e)
    {
        switch (e.gesture)
        {
        case Touch::Gesture::SwipeRight: showHome(); break;
        case Touch::Gesture::SwipeUp: changePage(+1); break;   // content moves up: show later sites
        case Touch::Gesture::SwipeDown: changePage(-1); break;
        case Touch::Gesture::Tap:
        {
            int index = hitTest(e.x, e.y);
            if (index >= 0) showCode(index);
            break;
        }
        default: break;
        }
    }

    int SitesView::pageCount() const
    {
        return (Sites::count() + Screen::LIST_ROWS - 1) / Screen::LIST_ROWS;
    }

    void SitesView::drawPage()
    {
        for (int16_t row = 0; row < Screen::LIST_ROWS; row++)
        {
            size_t index = page * Screen::LIST_ROWS + row;
            if (index >= Sites::count()) {
              break;
            }
            Screen::writeListRow(row, Sites::label(Sites::get(index)));
        }
        Screen::writePageIndicator(page, pageCount());
    }

    void SitesView::changePage(int delta)
    {
        int next = page + delta;
        if (next < 0 || next >= pageCount()) return;
        page = next;
        drawPage();
    }

    int SitesView::hitTest(int16_t x, int16_t y) const
    {
        if (x < Screen::LIST_LEFT || x >= Screen::LIST_RIGHT) return -1;
        if (y < Screen::LIST_TOP) return -1;
        int row = (y - Screen::LIST_TOP) / Screen::LIST_ROW_H;
        if (row >= Screen::LIST_ROWS) return -1;
        size_t index = page * Screen::LIST_ROWS + row;
        return index < Sites::count() ? (int)index : -1;
    }
}

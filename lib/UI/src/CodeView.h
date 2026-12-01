#pragma once
#include <cstdint>
#include <TOTP/Sites.h>
#include "View.h"

namespace UI
{
    // TOTP code and countdown for one site.
    class CodeView : public View
    {
      size_t siteIndex = 0;
      char issuer[sizeof(Site::issuer)] = {};
      char account[sizeof(Site::account)] = {};
      uint32_t enteredMs = 0;

      // on change, update the code onscreen
      uint64_t lastCounter = UINT64_MAX;
      // on change, update the countdown onscreen
      uint32_t lastRemaining = UINT32_MAX;
      bool showingSyncMessage = false;

      public:
        void setSite(size_t index);
        // indices shift when sites are added or removed, so find ours again
        void onSitesChanged();

        void enter() override;
        void onTouch(const Touch::Event& e) override;
        void tick() override;
        bool needsSecondUpdates() const override { return true; }
    };
}

#pragma once
#include <cstdint>

namespace BLE
{
    void start();
    void end();

    // True while a laptop is pairing and the user needs to check that the
    // 6-digit pin matches the one shown on the laptop.
    bool pendingPairing(uint32_t& pin);
    void answerPairing(bool accept);

    // Delete all bonded devices and disconnect everyone; they'll have to pair
    // again. Radio must be on. False if a bond couldn't be deleted.
    bool forgetDevices();

    // is central (phone, laptop) connected
    bool isConnected();
}

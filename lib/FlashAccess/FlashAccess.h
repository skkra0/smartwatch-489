#ifndef FLASH_ACCESS_H
#define FLASH_ACCESS_H

#include <Arduino.h>

namespace FlashAccess
{
    struct WiFiCredentials {
      String ssid;
      String pw;
    };
    void setup();
    void saveSteps(uint32_t steps);
    uint32_t loadSteps();
    struct WiFiCredentials loadWiFi();
    void saveWiFi(String& ssid, String& pw);
    void saveHeartRateSample(uint8_t heartRate);
}

#endif

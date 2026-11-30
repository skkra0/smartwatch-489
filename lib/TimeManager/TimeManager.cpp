#include "TimeManager.h"
#include <Arduino.h>
#include <atomic>
#include <Debug.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <sys/time.h>
#include <time.h>

#include <FlashAccess.h>

namespace
{
    const char* ntpServer = "pool.ntp.org";

    // 2020-01-01 00:00:00 GMT
    constexpr time_t MIN_VALID_EPOCH = 1577836800;

    // system clock will hold UTC. local time = UTC + offset
    //
    // use atomics to avoid racing with the NimBLE task that updates these
    std::atomic<int32_t> offsetSeconds{0};
    std::atomic<bool> timeChanged{false};
    time_t lastMinute = -1; // only touched by consumeTimeChanged(), on the main loop

    bool getLocal(struct tm* out)
    {
        // current unix time
        time_t now = time(nullptr);
        if (now < MIN_VALID_EPOCH) return false;
        time_t local = now + offsetSeconds.load();

        // to broken down time
        gmtime_r(&local, out);
        return true;
    }

    // Get current UTC offset over HTTP
    bool fetchOffset(int32_t& off) {
      HTTPClient http;
      http.begin("http://ip-api.com/line/?fields=offset"); // UTC offset in seconds
      http.setTimeout(3000);
      bool ok = false;
      if (http.GET() == HTTP_CODE_OK) {
          String res = http.getString(); res.trim();
          if (res.length()) {
            off = res.toInt();
            ok = true;
          }
      }
      http.end();
      return ok;
    }
}

namespace TimeManager
{
    // depends on FlashAccess
    bool setup()
    {
      // load saved credentials
      // in production, enable flash encryption to protect these
      auto wifi = FlashAccess::loadWiFi();
      if (wifi.ssid == "") {
        return false;
      }
      WiFi.begin(wifi.ssid, wifi.pw);
      int attempts = 0;
      while (WiFi.status() != WL_CONNECTED && attempts < 25) {
        delay(500);
        attempts++;
      }

      if (WiFi.status() == WL_CONNECTED) {
        configTime(0, 0, ntpServer); // keep the system clock in UTC
        int syncAttempts = 0;
        while (!isTimeSet() && syncAttempts < 10) {
          delay(500);
          syncAttempts++;
        }

        if (!isTimeSet()) {
            DEBUG_PRINTLN("failed to sync time");
            WiFi.disconnect(true);
            WiFi.mode(WIFI_OFF);
            return false;
        }

        timeChanged = true;

        int32_t offset;
        if (fetchOffset(offset)) {
          offsetSeconds = offset;
        } 

        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);

        return true;
      }


      DEBUG_PRINTLN("failed to connect to wifi");

      return false;
    }

    void setTime(time_t utc, int16_t offsetMinutes)
    {
        offsetSeconds = (int32_t)offsetMinutes * 60;
        setTime(utc);
    }

    void setTime(time_t utc)
    {
        timeval tv{utc, 0};
        settimeofday(&tv, nullptr);
        timeChanged = true;
    }

    bool isTimeSet()
    {
        return time(nullptr) >= MIN_VALID_EPOCH;
    }

    bool consumeTimeChanged()
    {
        bool changed = timeChanged.exchange(false);

        // UTC offsets are whole minutes, so UTC and local minutes roll over together.
        time_t minute = time(nullptr) / 60;
        if (minute != lastMinute)
        {
            lastMinute = minute;
            changed = true;
        }
        return changed;
    }

    uint64_t microsUntilNextMinute()
    {
        timeval tv;
        gettimeofday(&tv, nullptr);
        uint64_t intoMinute = (uint64_t)(tv.tv_sec % 60) * 1000000ULL + tv.tv_usec;
        return 60000000ULL - intoMinute;
    }

    uint64_t microsUntilNextSecond()
    {
        timeval tv;
        gettimeofday(&tv, nullptr);
        return 1000000ULL - tv.tv_usec;
    }

    String getTimeString(void)
    {
        struct tm timeinfo;
        if (!getLocal(&timeinfo)) {
            return "--:--";
        }
        char buffer[10];
        strftime(buffer, sizeof(buffer), "%H:%M", &timeinfo);
        return String(buffer);
    }

    String getDateString(void)
    {
        struct tm timeinfo;
        if (!getLocal(&timeinfo)) {
            return "---";
        }
        char buffer[15];
        strftime(buffer, sizeof(buffer), "%b %d", &timeinfo);
        return String(buffer);
    }
}

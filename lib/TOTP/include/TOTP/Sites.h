#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <ctime>

struct Site
{
    char issuer[32] = {};
    char account[64] = {};
    uint8_t key[64] = {};
    uint8_t keyLen = 0;
    uint8_t algorithm = 0; // 0 = SHA1 1 = SHA256 2 = SHA512
    uint8_t digits = 6;
    uint16_t period = 30;

    bool operator<(const Site& other) const {
      int c = strcmp(issuer, other.issuer);
      if (c != 0) {
        return c < 0;
      }
      return strcmp(account, other.account) < 0;
    }
};

namespace Sites
{

    void setup();

    size_t count();
    const Site& get(size_t i);
    int indexOf(const char* issuer, const char* account); // -1 if missing
    const char* label(const Site& site);                  // issuer, or account if no issuer
    bool code(const Site& site, time_t now, uint32_t& code); // false if the site's params are invalid

    // queue upsert or remove task to be applied by drainSiteJobs
    bool submitUpsert(const Site& site);
    bool submitRemove(const char* issuer, const char* account);

    bool drainSiteJobs();
}

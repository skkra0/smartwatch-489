#include <Arduino.h>
#include <Debug.h>
#include <Preferences.h>
#include <nvs.h>
#include <algorithm>
#include <cstring>
#include <strings.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#include <TOTP/Sites.h>
#include "TOTP.h"

namespace
{
    constexpr int MAX_SITES = 32;

    constexpr const char* NAMESPACE = "totp";

    Preferences prefs;
    Site sites[MAX_SITES];
    size_t n = 0;

    // Changes from other tasks wait here until tick() applies them on the main loop.
    // Defined here, not in the header: an anonymous namespace in a header gives every
    // .cpp file that includes it its own separate queue.
    struct Job {
        bool upsert;
        Site site; // for a remove only issuer and account are set
    };
    constexpr UBaseType_t JOB_QUEUE_LEN = 4;
    QueueHandle_t jobQueue = nullptr;

    int find(const char* issuer, const char* account) {
        for (size_t i = 0; i < n; i++) {
            if (strcmp(sites[i].issuer, issuer) == 0 && strcmp(sites[i].account, account) == 0) return (int)i;
        }
        return -1;
    }

    inline uint32_t hash_site(const char* issuer, const char* account) {
      // todo: handle hash collisions
      uint64_t h = 0x811c9dc5;
      uint32_t prime = 0x01000193;
      for (; *issuer != '\0'; issuer++) {
        h *= prime;
        h ^= *issuer;
      }

      // separator
      h *= prime;
      h ^= 0;

      for (; *account != '\0'; account++) {
        h *= prime;
        h ^= *account;
      }

      return h;
    }

    void make_key(char (&key)[15], const char* issuer, const char* account) {
      // will be at most 11 bytes
      std::snprintf(key, sizeof(key), "s%u", (unsigned)hash_site(issuer, account));
    }

    bool upsert(Site& site) {
      int i = find(site.issuer, site.account);
      if (i < 0 && n == MAX_SITES) return false;

      char key[15];
      make_key(key, site.issuer, site.account);
      if (prefs.putBytes(key, &site, sizeof(Site)) != sizeof(Site)) return false;

      if (i >= 0) {
        sites[i] = site;
      } else {
        sites[n++] = site;
        std::sort(sites, sites + n);
      }
      return true;
    }

    bool remove(const char* issuer, const char* account) {
      int i = find(issuer, account);
      if (i < 0) return false;

      char key[15];
      make_key(key, issuer, account);
      if (!prefs.remove(key)) return false;

      // shift down so the list stays sorted
      for (size_t j = i; j + 1 < n; j++) sites[j] = sites[j + 1];
      n--;
      memset(&sites[n], 0, sizeof(Site)); // don't leave the secret behind
      return true;
    }
};

namespace Sites {
  void setup() {
    // todo: validate entries read from flash
    if (jobQueue == nullptr) jobQueue = xQueueCreate(JOB_QUEUE_LEN, sizeof(Job));
    prefs.begin(NAMESPACE, false);
    nvs_iterator_t it = nvs_entry_find("nvs", NAMESPACE, NVS_TYPE_BLOB);
    while (it != nullptr && n < MAX_SITES) {
      nvs_entry_info_t info;
      nvs_entry_info(it, &info);
      prefs.getBytes(info.key, &sites[n], sizeof(Site));
      n++;

      it = nvs_entry_next(it);
    }
    nvs_release_iterator(it);

    std::sort(sites, sites + n);
  }

  size_t count() { return n; }

  const Site& get(size_t i) { return sites[i]; }

  int indexOf(const char* issuer, const char* account) { return find(issuer, account); }

  const char* label(const Site& site) { return site.issuer[0] ? site.issuer : site.account; }

  bool code(const Site& site, time_t now, uint32_t& code) {
    return TOTP::totp(site.key, site.keyLen, now, code, site.digits, site.period, (TOTP::Algorithm)site.algorithm);
  }

  bool submitUpsert(const Site& site) {
    if (jobQueue == nullptr) return false;
    Job job;
    job.upsert = true;
    job.site = site;

    // timeout 0
    bool ok = xQueueSend(jobQueue, &job, 0) == pdTRUE;
    memset(&job.site, 0, sizeof(Site)); // xQueueSend copies
    return ok;
  }

  bool submitRemove(const char* issuer, const char* account) {
    if (jobQueue == nullptr) return false;
    Job job;
    job.upsert = false;
    strlcpy(job.site.issuer, issuer, sizeof(job.site.issuer));
    strlcpy(job.site.account, account, sizeof(job.site.account));
    return xQueueSend(jobQueue, &job, 0) == pdTRUE;
  }

  bool drainSiteJobs() {
    if (jobQueue == nullptr) return false;
    bool changed = false;
    Job job;
    while (xQueueReceive(jobQueue, &job, 0) == pdTRUE) {
      changed |= job.upsert ? upsert(job.site) : remove(job.site.issuer, job.site.account);
    }
    memset(&job.site, 0, sizeof(Site));
    return changed;
  }
}

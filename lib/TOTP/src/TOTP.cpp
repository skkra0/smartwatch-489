#include "mbedtls/md.h"
#include <cstring>

#include "TOTP.h"

namespace {
  constexpr size_t MAX_HASH_LEN = 64; // SHA-512
  constexpr uint32_t POW10[] = {1, 10, 100, 1000, 10000, 100000, 1000000, 10000000, 100000000, 1000000000};

  // RFC 4226 section 5.3; the offset comes from the last byte, so it works for any hash length
  uint32_t dynamicTruncate(const uint8_t* hash, size_t hashLen) {
    uint8_t offset = hash[hashLen - 1] & 0x0f;
    return (uint32_t)(hash[offset] & 0x7f) << 24
         | (uint32_t)hash[offset + 1] << 16
         | (uint32_t)hash[offset + 2] << 8
         | (uint32_t)hash[offset + 3];
  }

  mbedtls_md_type_t mdType(TOTP::Algorithm algorithm) {
    switch (algorithm) {
      case TOTP::Algorithm::SHA1:   return MBEDTLS_MD_SHA1;
      case TOTP::Algorithm::SHA256: return MBEDTLS_MD_SHA256;
      case TOTP::Algorithm::SHA512: return MBEDTLS_MD_SHA512;
    }
    return MBEDTLS_MD_NONE;
  }
}

namespace TOTP {
  bool hotp(const uint8_t* key, size_t keyLen, uint64_t counter, uint32_t& code, uint8_t digits,
            Algorithm algorithm) {
    if (digits < 1 || digits > 9) return false;

    uint8_t msg[8];
    for (int i = 7; i >= 0; i--) {
      msg[i] = counter & 0xff;
      counter >>= 8;
    }

    const mbedtls_md_info_t* md = mbedtls_md_info_from_type(mdType(algorithm));
    if (md == nullptr) return false;
    size_t hashLen = mbedtls_md_get_size(md);

    uint8_t hash[MAX_HASH_LEN];
    if (hashLen > sizeof(hash) || mbedtls_md_hmac(md, key, keyLen, msg, sizeof(msg), hash) != 0) {
      return false;
    }

    code = dynamicTruncate(hash, hashLen) % POW10[digits];
    return true;
  }

  bool totp(const uint8_t* key, size_t keyLen, time_t now, uint32_t& code, uint8_t digits, uint32_t period,
            Algorithm algorithm) {
    if (now < 0 || period == 0) return false;
    return hotp(key, keyLen, (uint64_t)now / period, code, digits, algorithm);
  }

  uint32_t secondsRemaining(time_t now, uint32_t period) {
    if (now < 0 || period == 0) return 0;
    return period - (uint32_t)(now % period);
  }
}

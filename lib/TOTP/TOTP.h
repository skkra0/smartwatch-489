#pragma once
#include <cstddef>
#include <cstdint>
#include <ctime>

#include "Sites.h"

namespace TOTP {
  constexpr uint32_t DEFAULT_PERIOD = 30;
  constexpr uint8_t DEFAULT_DIGITS = 6;

  enum class Algorithm : uint8_t { SHA1 = 0, SHA256 = 1, SHA512 = 2 };

  bool hotp(const uint8_t* key, size_t keyLen, uint64_t counter, uint32_t& code,
            uint8_t digits = DEFAULT_DIGITS, Algorithm algorithm = Algorithm::SHA1);

  bool totp(const uint8_t* key, size_t keyLen, time_t now, uint32_t& code,
            uint8_t digits = DEFAULT_DIGITS, uint32_t period = DEFAULT_PERIOD,
            Algorithm algorithm = Algorithm::SHA1);

  uint32_t secondsRemaining(time_t now, uint32_t period = DEFAULT_PERIOD);
}

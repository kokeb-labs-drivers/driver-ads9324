// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file log_wrong_parameters.cpp
 * @brief Must NOT compile: a `Log` hook with the wrong parameters is a mistake, not "no hook"
 * (handbook KB-CPP20-007).
 *
 * EXPECT: Log hook must be
 */
#include <cstddef>
#include <cstdint>

#include "ads9324.hpp"

class WrongHookPort : public ads9324::SpiInterface<WrongHookPort> {
public:
  bool EnsureInitialized() noexcept {
    return true;
  }
  bool Transfer(const uint8_t* tx, uint8_t* rx, std::size_t len) noexcept {
    (void)tx;
    (void)rx;
    return len > 0U;
  }
  void DelayUs(uint32_t us) noexcept {
    (void)us;
  }
  void Log(const char* message) noexcept {
    static_cast<void>(message);
  }
};

int main() {
  WrongHookPort port;
  ads9324::ADS9324<WrongHookPort> sensor(port);
  return static_cast<int>(sensor.EnsureInitialized().error);
}

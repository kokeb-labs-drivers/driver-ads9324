// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file test_limits.cpp
 * @brief Register codes, limits, correction arithmetic, the calibration trigger used at start-up,
 * the bank selection before a switch-off and the read-back after a filter restart.
 */
#include <cstddef>
#include <cstdint>

#include "ads9324.hpp"
#include "test_support.hpp"

using namespace ads9324_test;
using ads9324::Config;
using ads9324::Error;
namespace reg = ads9324::reg;

namespace {

// The enumerators are the register codes (DRIVE_STRENGTH, Table 7-15).
static_assert(static_cast<uint32_t>(ads9324::DriveStrength::Normal) == 0U);
static_assert(static_cast<uint32_t>(ads9324::DriveStrength::Half) == 1U);
static_assert(static_cast<uint32_t>(ads9324::DriveStrength::Double) == 2U);
static_assert(static_cast<uint32_t>(ads9324::DriveStrength::OneAndHalf) == 3U);

// What a port is told about the bus.
static_assert(ads9324::kFrameIsAtomic);

// An address outside the register space reads as nothing, not out of bounds.
static_assert(ads9324::detail::Get(ads9324::detail::RegisterImage{}, reg::Bank::Common,
                                   reg::kAddressSpace) == 0U);

constexpr Error ValidateIoSupply(uint32_t millivolts) {
  ads9324::Supply s{};
  s.iovdd_mv = millivolts;
  return ads9324::detail::ValidateSupply(s);
}
static_assert(ValidateIoSupply(1699U) != Error::Ok);
static_assert(ValidateIoSupply(1700U) == Error::Ok);
static_assert(ValidateIoSupply(3600U) == Error::Ok);
static_assert(ValidateIoSupply(3601U) != Error::Ok);

// GAN = (expected - measured) * 65536 / measured, exactly 65536: 55 * 65.536 = 3604.48.
static_assert(ads9324::GainCorrectionFor(1055, 1000) == 3604);

static_assert(ads9324::kFrameBits == 24U);
// A test pattern steps on the group's own trigger, and crosstalk is for high speed, unless asked.
static_assert(!ads9324::TestPattern{}.step_every_convst);
static_assert(!ads9324::Config{}.low_speed_crosstalk);

// Only documented, writable registers are shadowed, and neither of the two that frame the bus.
static_assert(reg::IsShadowed(reg::Bank::Common, reg::kGenCfg3));
static_assert(!reg::IsShadowed(reg::Bank::Common, reg::kDeviceId));
static_assert(!reg::IsShadowed(reg::Bank::Common, reg::kDeviceStatus));
static_assert(!reg::IsShadowed(reg::Bank::Common, reg::kBankSel));
static_assert(!reg::IsShadowed(reg::Bank::Common, reg::kGenCfg1));

// The first code past the table averages nothing (it must not index past it).
// NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange): not an enumerator, on purpose
static_assert(ads9324::AverageFactor(static_cast<ads9324::AverageLength>(12)) == 1U);

// The longest data-ready timeout and glitch filter are accepted, one more is not.
constexpr Error ValidateReadyTimeout(uint32_t us) {
  ads9324::Sampling s{};
  s.ready_timeout_us = us;
  return ads9324::detail::ValidateSampling(s);
}
static_assert(ValidateReadyTimeout(ads9324::kReadyTimeoutMaxUs) == Error::Ok);
static_assert(ValidateReadyTimeout(ads9324::kReadyTimeoutMaxUs + 1U) != Error::Ok);

constexpr Error ValidateGlitch(uint8_t glitch) {
  ads9324::Config c{};
  c.window_glitch[0] = glitch;
  return ads9324::detail::ValidateExtras(c);
}
static_assert(ValidateGlitch(ads9324::kGlitchMax) == Error::Ok);
static_assert(ValidateGlitch(ads9324::kGlitchMax + 1U) != Error::Ok);

// Defaults: a test pattern carries the channel index, nothing is offset or corrected.
static_assert(ads9324::TestPattern{}.index_insertion);
static_assert(ads9324::Window{}.hysteresis == 0U);
static_assert(ads9324::Input{}.gain == 0);

// Without a digital filter one conversion start makes one result.
static_assert(ads9324::ResultsPerOutput(ads9324::Filter{}) == 1U);
static_assert(ads9324::PulsesPerResult(ads9324::Filter{}) == 1U);

/// BANK_SEL writes logged since the log was last cleared.
int BankSelects(const Ads9324Model& chip) {
  int n = 0;
  for (const FrameLog& f : chip.log) {
    n += (f.is_register_frame && (f.addr == reg::kBankSel)) ? 1 : 0;
  }
  return n;
}

} // namespace

TEST_CASE("Start-up calibration uses the configured CONVST trigger") {
  Config c{};
  c.calibration.run_at_start = true;
  c.calibration.trigger = ads9324::CalibrationTrigger::SingleShot;
  MinimalPort single;
  ads9324::ADS9324<MinimalPort> a(single, c);
  CHECK_EQ(a.EnsureInitialized().error, Error::Unsupported); // single shot drives CONVST itself
  c.calibration.trigger = ads9324::CalibrationTrigger::Continuous;
  MinimalPort continuous;
  continuous.state.chip.knobs.free_running_convst = true;
  ads9324::ADS9324<MinimalPort> b(continuous, c);
  CHECK_EQ(b.EnsureInitialized().error, Error::Ok);
}

TEST_CASE("PowerDown and Deinitialize select the bank again, whatever the cache says") {
  Rig rig;
  REQUIRE(rig.Init());
  REQUIRE(rig.drv.PowerDown().ok()); // leaves the common bank selected
  rig.Chip().log.clear();
  REQUIRE(rig.drv.PowerDown().ok());
  CHECK(BankSelects(rig.Chip()) > 0);
  rig.Chip().log.clear();
  REQUIRE(rig.drv.Deinitialize().ok());
  CHECK_EQ(BankSelects(rig.Chip()), 1);
}

TEST_CASE("A read-back asked for is done after a filter restart too") {
  Rig rig;
  REQUIRE(rig.Init());
  Config c{};
  c.filter = ads9324::Filter{ads9324::FilterKind::BlockAverage, ads9324::AverageLength::X8,
                             ads9324::FirFilter::Fir1, false};
  c.inputs[0].range = ads9324::InputRange::V10;
  rig.Chip().knobs.flip_in_channel_banks_only = true;
  rig.Chip().knobs.flip_reply_bit = 0;
  CHECK_EQ(rig.drv.ApplyConfig(c, ads9324::Verify::ReadBack).error, Error::VerifyFailed);
}

TEST_CASE("A disabled calibration is not turned on again by the next configuration write") {
  Rig rig;
  REQUIRE(rig.Init());
  REQUIRE(rig.drv.RunAdcCalibration().ok());
  REQUIRE(rig.drv.DisableAdcCalibration().ok());
  Config c{};
  c.inputs[0].range = ads9324::InputRange::V10;
  REQUIRE(rig.drv.ApplyConfig(c).ok());
  CHECK_EQ(rig.Chip().CalMode(), 0U);
}

TEST_CASE("The SYSREF edges are more than one CONVST period apart") {
  Config c{};
  c.sampling.convst_hz = 100'000; // a period of 10 us
  Rig rig(c);
  rig.Chip().knobs.convst_hz = c.sampling.convst_hz;
  REQUIRE(rig.Init());
  c.filter = ads9324::Filter{ads9324::FilterKind::BlockAverage, ads9324::AverageLength::X8,
                             ads9324::FirFilter::Fir1, false};
  const uint64_t before = rig.port.state.delays_us;
  REQUIRE(rig.drv.ApplyConfig(c).ok());
  CHECK(rig.port.state.delays_us - before >= 11U); // one wait, longer than a period
}

TEST_CASE("A reset that fails leaves the driver uninitialised") {
  Rig rig;
  REQUIRE(rig.Init());
  rig.Chip().knobs.stuck_sdout = true;
  CHECK(!rig.drv.Reset(ads9324::ResetKind::Software).ok());
  rig.Chip().knobs.stuck_sdout = false;
  CHECK_EQ(rig.drv.MeasureOnce().error, Error::NotInitialized);
}

TEST_CASE("A calibration on a dead reply line is not reported as done") {
  Rig rig;
  REQUIRE(rig.Init());
  rig.Chip().knobs.stuck_sdout = true;
  CHECK(!rig.drv.RunAdcCalibration().ok());
}

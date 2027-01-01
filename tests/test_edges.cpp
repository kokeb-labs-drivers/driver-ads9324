// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file test_edges.cpp
 * @brief Where each register field sits, the timing and supply figures of the data sheet, and the
 * rounding and range edges of the conversions and of the configuration checks.
 */
#include <cstdint>

#include "test_support.hpp"

using namespace ads9324;
namespace reg = ads9324::reg;

TEST_CASE("each register field sits at the position of its register map entry") {
  CHECK_EQ(reg::GenCfg1ReadAddress::kMask, 0xFF00U);
  CHECK_EQ(reg::DaisyLocation::kMask, 0xF00U);
  CHECK_EQ(reg::DaisyDevices::kMask, 0xF0U);
  CHECK_EQ(reg::DoutLaneSel::kMask, 0x30U);
  CHECK_EQ(reg::DoutLength::kMask, 0xCU);
  CHECK_EQ(reg::AlarmMask::kMask, 0xFF00U);
  CHECK_EQ(reg::DrdyAlrmSel::kMask, 0xFU);
  CHECK_EQ(reg::DriveStrengthField::kMask, 0x3U);
  CHECK_EQ(reg::DelaySdout::kMask, 0x7000U);
  CHECK_EQ(reg::DelayD3::kMask, 0xE00U);
  CHECK_EQ(reg::DelayD2::kMask, 0x1C0U);
  CHECK_EQ(reg::DelayD1::kMask, 0x38U);
  CHECK_EQ(reg::DelayD0::kMask, 0x7U);
  CHECK_EQ(reg::DelayD7::kMask, 0xE00U);
  CHECK_EQ(reg::DelayD6::kMask, 0x1C0U);
  CHECK_EQ(reg::DelayD5::kMask, 0x38U);
  CHECK_EQ(reg::DelayD4::kMask, 0x7U);
  CHECK_EQ(reg::AdcChSel::kMask, 0x70U);
  CHECK_EQ(reg::AdcNumSel::kMask, 0xCU);
  CHECK_EQ(reg::AdcCalMode::kMask, 0x3U);
  CHECK_EQ(reg::FirFiltSel::kMask, 0x7000U);
  CHECK_EQ(reg::MvgAvgLen::kMask, 0xF00U);
  CHECK_EQ(reg::BlkAvgOsr::kMask, 0xF0U);
  CHECK_EQ(reg::CmeCorrEn::kMask, 0x80U);
  CHECK_EQ(reg::CmRange::kMask, 0x70U);
  CHECK_EQ(reg::InputRangeField::kMask, 0x7U);
  CHECK_EQ(reg::PgaBw::kMask, 0x3U);
  CHECK_EQ(reg::OffsetField::kMask, 0x3FFU);
  CHECK_EQ(reg::GainField::kMask, 0x3FFFU);
  CHECK_EQ(reg::DwcGlitchFilt::kMask, 0xF00U);
  CHECK_EQ(reg::DwcHighTh::kMask, 0xFF00U);
  CHECK_EQ(reg::DwcLowTh::kMask, 0xFFU);
  CHECK_EQ(reg::TpMode::kMask, 0x70U);
}

TEST_CASE("the timing and electrical figures are the data sheet's") {
  CHECK_EQ(kPowerUpMs, 30U);
  CHECK_EQ(kResetMs, 30U);
  CHECK_EQ(kResetPulseUs, 1000U);
  CHECK_EQ(kConvstHighMinNs, 50U);
  CHECK_EQ(kConvstLowMinNs, 50U);
  CHECK_EQ(kDrdyLowDelayNs, 350U);
  CHECK_EQ(kConversionNs, 1250U);
  CHECK_EQ(kInternalVrefMv, 4096U);
  CHECK_EQ(kMaxFrameBytes, 50U);
  CHECK_EQ(kSpiMode, 0U);
  CHECK(kMsbFirst);
  CHECK(!kContinuousWord);
  CHECK_EQ(kMinCsHighNs, 16U);
  CHECK_EQ(kCsSetupNs, 16U);
  CHECK_EQ(kCsHoldNs, 16U);
}

TEST_CASE("the gain correction rounds half away from zero on either sign") {
  // (expected - measured) * 65536 / measured.
  CHECK_EQ(GainCorrectionFor(131'073, 131'072), 1);
  CHECK_EQ(GainCorrectionFor(131'071, 131'072), -1);
  CHECK_EQ(GainCorrectionFor(-131'073, -131'072), 1);
  CHECK_EQ(GainCorrectionFor(-131'071, -131'072), -1);
  CHECK_EQ(GainCorrectionFor(393'219, 393'216), 1);
  CHECK_EQ(GainCorrectionFor(393'217, 393'216), 0);
  CHECK_EQ(GainCorrectionFor(5, 0), 0);
}

TEST_CASE("a code converts to microvolts rounded half away from zero") {
  CHECK_EQ(CodeToMicrovolts(0, InputRange::V5), 0);
  CHECK_EQ(CodeToMicrovolts(1, InputRange::V5), 153);
  CHECK_EQ(CodeToMicrovolts(-1, InputRange::V5), -153);
  CHECK_EQ(CodeToMicrovolts(2048, InputRange::V2_5), 156'250);
  CHECK_EQ(CodeToMicrovolts(-2048, InputRange::V2_5), -156'250);
  // 64 x 2 500 000 / 32768 = 4882.8125; 1 x 6 250 000 / 32768 = 190.73.
  CHECK_EQ(CodeToMicrovolts(64, InputRange::V2_5), 4883);
  CHECK_EQ(CodeToMicrovolts(-64, InputRange::V2_5), -4883);
}

TEST_CASE("sampling and supply limits are accepted at their ends and refused one step out") {
  const auto sampling = [](uint32_t hz, uint32_t timeout_us) {
    Config c{};
    c.sampling.convst_hz = hz;
    c.sampling.ready_timeout_us = timeout_us;
    return Validate(c) == Error::Ok;
  };
  CHECK(sampling(100'000, 1) && sampling(1'000'000, 200'000));
  CHECK(!sampling(99'999, 1) && !sampling(1'000'001, 1));
  CHECK(!sampling(100'000, 0) && !sampling(100'000, 200'001));
  const auto supply = [](uint32_t v5, uint32_t v1v8, uint32_t io) {
    Config c{};
    c.supply.avdd_5v_mv = v5;
    c.supply.avdd_1v8_mv = v1v8;
    c.supply.iovdd_mv = io;
    return Validate(c) == Error::Ok;
  };
  CHECK(supply(0, 0, 0) && supply(4750, 1700, 1700) && supply(5250, 1900, 3600));
  CHECK(!supply(4749, 0, 0) && !supply(5251, 0, 0));
  CHECK(!supply(0, 1699, 0) && !supply(0, 1901, 0));
  CHECK(!supply(0, 0, 1699) && !supply(0, 0, 3601));
}

TEST_CASE("an empty frame claims no channel and no alert") {
  const Frame f{};
  for (std::size_t i = 0; i < 16U; ++i) {
    CHECK(f.raw[i] == 0U && f.codes[i] == 0 && f.low_byte[i] == 0U && f.microvolts[i] == 0);
  }
  CHECK(f.present_mask == 0U && f.clipped_mask == 0U && f.diag == 0U && f.prbs == 0U);
  CHECK(!f.window_alert && !f.reset_detected);
}

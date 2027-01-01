# Changelog

All notable changes to this repository are listed here. Versions follow [Semantic Versioning](https://semver.org/).
Entries under **Breaking** need source changes in code that used the affected API; any of them calls for a major
version bump (a minor bump before 1.0).

## [Unreleased]

### Breaking

- A `CaptureLanes()`, `GpioGet()`, `GpioSet()` or `Log()` hook with the wrong parameters is a compile error. It was
  taken for a missing hook and never called. A port with such a member under a hook's name must correct its
  signature or rename it.

### Added

- Tests of the register and table values, limits and edges. Mutation testing is now a check of the CI gate at
  the standard level (80 % kill rate); mutants that cannot change behaviour are listed with their reason in
  `_config/mutation-equivalents.yml`.
- ADS9324 driver, first version: start-up and reset with an identity check, the three register banks (the AIN9 to
  AIN16 bank is laid out in reverse order and is mapped per channel), per-channel range, input type, bandwidth,
  offset, gain, phase delay and window, data readout on 1, 2, 4 or 8 lanes with 16- or 24-bit words, the DIAG
  byte, the randomizer and all 15 channel modes, block-average, moving-average and FIR filters, the window
  comparator and the alarm pin, the ADC calibration, reference selection, test patterns, a data-path self-test,
  standby and wake, and a compile-time checked configuration.
- A host example, an ESP-IDF example with GPIO hooks for CONVST, RESET and DRDY, and an independent chip model with
  a knob for every assumption the datasheet leaves open.
- The daisy chain is out of scope: `Validate()` returns `Unsupported` for it (see the Limitations page).
- Declares its hardware level in `driver.yml` (`hardware.level: H0`, host model only) and in the README badge; nothing
  in this driver is verified on a chip.

### Changed

- The ESP32 examples build with espidf-tools v1.1.0, which takes ESP-IDF v5.5.7 (Mbed TLS 3.6.8 security fixes) instead
  of the moving `release/v5.5`; the CI container has the same commit.
- **plan-driver skill: the driver stands on its own.** The plan no longer surveys kb-core or proposes
  concepts to it; section 5 lists what the driver asks of its own port and board instead.
- Takes driver-template #45: `tools/preflight.sh --container` also runs the ESP32 example builds and the MISRA scan, and
  the host tests accept the GCC 10 floor.
- Builds and passes its tests with the declared compiler floor, GCC 10 and Clang 13 (`language.compilers`), as the
  weekly floor job checks.
- The `_u8`, `_u16` and `_u32` literal operators are `constexpr` instead of `consteval` on Clang 13 (Clang 13 leaves a
  consteval call in a template member unevaluated and then fails to link); a literal that does not fit is still a
  compile error where it is a constant expression, and traps where it is not. Other compilers are unchanged.

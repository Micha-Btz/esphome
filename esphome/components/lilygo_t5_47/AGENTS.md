# LilyGo T5 4.7" branch notes for agents

This branch (`lilygo_5_4_adc_fix`) is based on ESPHome `2026.12.3`. The upstream
`AGENTS.md` at the repository root still applies to the rest of the project; this
file contains the branch-specific context for `esphome/components/lilygo_t5_47`.

## Goal

Make the LilyGo T5 4.7" e-paper display work with ESPHome 2026.12.3 and ESP-IDF
6.1.1, in a self-contained fork that can be used directly to build `lilygo.yaml`
without pulling old external repositories.

The user's previous fork `Micha-Btz/esphome@lilygo-t5-47` was based on ESPHome
2023.12.9 and pulled `daernsinstantfortress/platformio-epdiy-monochrome`, which in
turn pulled `daernsinstantfortress/epdiy@lilygo-t5-47`. Those legacy libraries
fail to compile on ESP-IDF 6 because ADC, RMT and GPIO matrix driver APIs were
removed. This branch keeps that exact hardware definition but vendors and patches
the driver libraries inside the component.

## Hardware definition (do not change without user confirmation)

- Board: LilyGo T5 4.7" e-paper (original ESP32, 960x540, monochrome).
- Panel: ED047TC1, build flags `CONFIG_EPD_DISPLAY_TYPE_ED047TC1` and
  `CONFIG_EPD_BOARD_REVISION_LILYGO_T5_47`.
- Driver: `epdiy` plus the thin `eink.c` monochrome wrapper
  (`eink_init`, `eink_power_on`, `eink_power_off`, `eink_render_advanced`).
- Battery voltage: ADC1 channel 0 / GPIO 36 with a 2:1 divider.
- The upstream `lilygo_t5_47/touchscreen` platform is kept from ESPHome
  2026.12.3; do not downgrade it to the old fork's copy.

## Architecture and decisions

- `third_party/epdiy` and `third_party/epdiy_monochrome` are local PlatformIO
  libraries registered through `cg.add_library("file://...")` from
  `add_epdiy_library()` in `__init__.py`. ESPHome's ESP-IDF backend converts them
  into IDF components and resolves the local `epdiy` dependency by name.
  The directory is called `third_party` because the repository's `.gitignore`
  ignores `lib/`, `CMakeLists.txt` and `Makefile`; `CMakeLists.txt` inside
  `third_party/epdiy/src/epd_driver` is force-added because it declares the
  correct IDF component requirements when built standalone.
- Build flags are set once in `add_epdiy_library()`, including
  `-DCONFIG_I2C_SUPPRESS_DEPRECATE_WARN=1` to silence the legacy I2C warning
  from the vendored (unused on this board) `pca9555.c` / `tps65185.c`.
- Component C++ uses ESP-IDF headers only (`esp_attr.h`, `esp_sleep.h`,
  `esp_adc/adc_oneshot.h`, `esphome/core/hal.h`); `<Arduino.h>` is not needed,
  so the component works with both `esp-idf` and `arduino` frameworks.
- IDF 6 migrations keep `#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(6, 0, 0)`
  guards where the old IDF 4/5 code path is still valid.
- Upstream `vroland/epdiy` has IDF 6 support but a different rendering API;
  porting `eink.c` to it is intentionally out of scope for this branch.

## Patch history (one concern per commit)

1. Port `display` and `sensor` from `Micha-Btz/esphome@lilygo-t5-47` and vendor
   `epdiy` + `epdiy_monochrome`, wired via local `file://` libraries.
2. `display/lilygo_t5_47_display.h`: remove `esp_adc_cal.h`, `<Arduino.h>` and
   obsolete version guards; include `esp_attr.h` and `esp_sleep.h`.
3. `sensor`: move battery ADC to `esp_adc/adc_oneshot.h` (ADC1, channel 0,
   11 dB, 12-bit) while keeping the original voltage scaling.
4. `epd_temperature.c` + `CMakeLists.txt`: move temperature ADC to
   `adc_oneshot`/`adc_cali_scheme`; require `esp_adc` on IDF 5+.
5. `rmt_pulse.c`: IDF 6 LL-based RMT pulse path derived from upstream
   `vroland/epdiy`'s `rmt_compat.c`.
6. `i2s_data_bus.c`: `soc/gpio_sig_map.h`, `esp_rom_gpio_connect_out_signal()`
   and `PERIPH_RCC_ATOMIC()` + `i2s_ll_*` for I2S1 clock enable/reset.
7. Suppress legacy I2C end-of-life warning.
8. Branch documentation (`AGENTS.md`, `README.md`, and root `README.md` note).
9. Follow-up IDF 6 compile fixes: `rmt_item32_t` pointer cast, `esp_sleep_get_wakeup_causes()`
   and log format strings.
10. Battery sensor uses `ADC_ATTEN_DB_12` (IDF 6's replacement for `ADC_ATTEN_DB_11`,
    matching ESPHome's `"11db"` mapping) and passes the `esp_err_t` plus a reason to
    `mark_failed()`. Do **not** define `ADC_ATTEN_DB_11` as a numeric value or cast:
    `adc_atten_t` is a dense enum (0, 1, 2, 3), so `(adc_atten_t) 11` is invalid and
    makes `adc_oneshot_config_channel()` fail at runtime.

## Rules for further changes

- Do not reintroduce `driver/adc.h`, `esp_adc_cal.h`, `driver/rmt.h`,
  `gpio_matrix_out()`, `PERIPH_I2S1_MODULE` or `<Arduino.h>` in the component
  or vendored driver.
- Keep changes small and incremental: one logical fix per commit, then refresh
  the patch export with:
  `git format-patch 2026.12.3..lilygo_5_4_adc_fix -o ../patches`
- Verify Python codegen where possible (`python3 -m esphome config <yaml>`),
  and ask the user to run `esphome compile <yaml>` on a machine with the ESP-IDF
  6.1.1 toolchain; attach any new compiler errors to a follow-up patch.
- When testing this branch as an `external_components` source, use
  `refresh: always` or clear the cached checkout so ESPHome does not keep using
  the old `Micha-Btz/esphome` git clone.

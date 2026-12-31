# LilyGo T5 4.7" e-paper support (branch `lilygo_5_4_adc_fix`)

This branch is based on ESPHome `2026.12.3` and adds working support for the
**LilyGo T5 4.7" e-paper** (ED047TC1, 960x540 monochrome, original ESP32) with
**ESP-IDF 6.1.1**, the default framework since ESPHome 2026.12.

It exists because the previous component relied on external `epdiy` repositories
that still used ADC, RMT and GPIO matrix driver APIs removed in ESP-IDF 6.
Those driver sources are now vendored and patched inside this component, so no
external driver repository is required. See `AGENTS.md` in this directory for
the technical plan and patch history.

## Supported hardware

- LilyGo T5 4.7" e-paper (the 4.7" ED047TC1 variant from the original
  `Micha-Btz/esphome@lilygo-t5-47` fork; not the T5 S3 Pro or other sizes)
- Display: monochrome, 960x540, `eink_render_advanced()`
- Battery voltage sensor: ADC1 / GPIO 36
- Touchscreen: the existing ESPHome `lilygo_t5_47` touchscreen platform

## Using this branch for `lilygo.yaml`

### Option A: use it as an external component (recommended)

Keep your installed ESPHome 2026.12.3 CLI and point `external_components` at
this branch. Replace `<your-user>` with your GitHub username after pushing the
branch to your fork:

```yaml
external_components:
  - source: github://<your-user>/esphome@lilygo_5_4_adc_fix
    components: [lilygo_t5_47]
    refresh: always
```

`refresh: always` is recommended for the first build so ESPHome replaces the
cached checkout of the old `Micha-Btz/esphome` fork. You can change it back to
the default `1d` once the build succeeds.

Example configuration:

```yaml
esp32:
  board: esp32dev
  framework:
    type: esp-idf

display:
  - platform: lilygo_t5_47
    id: eink_display
    update_interval: 60s
    full_update_every: 1
    cycles_render: 20
    cycles_invert: 20
    lambda: |-
      it.print(10, 10, id(my_font), "Hello");

sensor:
  - platform: lilygo_t5_47
    name: "Battery Voltage"
    update_interval: 60s
```

### Option B: install ESPHome from this fork

```bash
pip install git+https://github.com/<your-user>/esphome.git@lilygo_5_4_adc_fix
```

With the fork installed as your ESPHome CLI, no `external_components` entry is
needed; `display:` and `sensor:` with `platform: lilygo_t5_47` work directly.

## Build and troubleshooting

```bash
esphome config lilygo.yaml
esphome compile lilygo.yaml
```

- If you still see errors about `driver/adc.h`, `driver/rmt.h`,
  `gpio_matrix_out` or `esp_adc_cal.h`, your `external_components` cache is
  stale: use `refresh: always` or delete
  `.esphome/external_components` and rebuild.
- The `CRITICAL WARNING` about the legacy I2C driver is suppressed by this
  branch; that driver is compiled but not used on the LILYGO_T5_47 board.
- Component source and patched drivers live in
  `esphome/components/lilygo_t5_47/`: `display/`, `sensor/` and
  `third_party/{epdiy,epdiy_monochrome}`.

## Patch files

Each fix is a separate commit on top of `2026.12.3`. The exported patches live
next to this fork in `../patches` (generated with `git format-patch`) so they can
be reviewed or applied individually.

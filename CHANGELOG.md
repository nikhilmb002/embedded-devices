# Changelog

## Unreleased

## v0.15.0 (2026-12-20)

- Generate byte-oriented SPI read functions, including W25Q32JV JEDEC ID,
  status register, and fast flash reads.
- Validate SPI transactions against independent fixtures and compare the
  W25Q32 drivers on the host simulator. Save the verified C and header
  from the same validation command.

## v0.14.0 (2026-12-20)

- Replay the Pico 2 and ESP32-S3 ADS1115 captures with both drivers and
  build a selectable generated-driver variant of the ESP32-S3 firmware.
- Validate reviewed device specifications with one command that generates,
  compiles, and replays the C driver against independent fixtures.
- Extract and generate multi-field I2C burst reads, with a 14-byte MPU6050
  example, and document the evidence for each supported generated driver.

## v0.13.0 (2026-12-20)

- Build an ESP32-S3 temperature example that generates its LM75B driver from
  a reviewed device specification and reads the sensor over hardware I2C.
- Publish the example's flash files through CI.

## v0.12.1 (2026-12-20)

- Replay real Pico 2 and ESP32-S3 ADS1115 captures in host CI and verify
  their transaction counts and recorded samples.

## v0.12.0 (2026-12-20)

- Add an ESP-IDF backend for synchronous I2C devices with repeated START
  register reads.
- Build an ESP32-S3 example that captures ADS1115 conversions over native USB
  and replays them with the existing host tool.

## v0.11.1 (2026-12-20)

- Emit the USB trace marker and hex payload on the same line so the serial
  capture tool can read the Pico 2 output directly.
- Document a successful replay of an ADS1115 trace captured on a Pico 2.

## v0.11.0 (2026-12-19)

- Build Pico 2 firmware that captures an ADS1115 conversion over USB and
  publishes its UF2 through CI.
- Save EI21 captures from a serial port or log and replay them with the host
  demo. The Pico and host examples share the same sampling routine.

## v0.10.0 (2026-12-19)

- Create I2C fault scenarios from recorded traces with simulated NACK,
  timeout, or I/O errors. Export each scenario as an EI21 file or C fixture.
- Verify expected errors in the ADS1115 replay demo and reject mismatched
  or incomplete replay sessions.

## v0.9.0 (2026-12-19)

- Open two I2C trace captures in a local browser and jump to their first
  differing transaction.
- Label transfers using named registers and PDF citations from reviewed
  device specifications.
- Export a capture as a C fixture for replay and regression tests.

## v0.8.0 (2026-12-19)

- Record, export, and replay I2C bus sessions. Includes a host ADS1115
  demonstration and tests for transfer errors, mismatches, and full buffers.
- Import the TI ADS1115 datasheet into a reviewable driver specification.
- Add a vendor-independent I2C extraction workflow and generated readers
  checked against TI ADS1115 and NXP LM75B transactions.
- Add a portable TMP117 temperature driver with host tests.
- Make the SSD1306 Pico 2 example buildable from a clean checkout and
  publish its UF2 as a CI artifact.
- Document the driver contribution workflow and add the MIT license file.

## v0.7.0 (2026-12-09)
- 1-Wire bus layer (`bus_onewire`, `onewire_dev`), Pico GPIO backend and host mock
- DS18B20 temperature sensor driver: ROM read, multi-drop search, scratchpad, 9-12 bit resolution, alarms, power-supply detection, parasite-power conversion
- Host tests for 1-Wire and DS18B20
- Wiring docs and `ds18b20_demo` example

## v0.6.0 (2026-11-29)
- ADS1115 16-bit I2C ADC driver: 4 channels, PGA, data rates, single-shot/continuous, comparator, thresholds
- Host tests for ADS1115

## v0.5.0 (2026-11-29)
- SPI bus layer (`bus_spi`, `spi_dev`), Pico SPI backend, host mock and flash simulator
- W25Q32 SPI NOR flash driver: JEDEC ID, read, page program, erase, status, power-down, reset
- Host tests for SPI and W25Q32
- Wiring docs for W25Q32

## v0.4.0
- WS2812 / WS2811 driver: 8-bit RGB, selectable wire order, global brightness, HSV helper
- Single-wire LED bus layer (`bus_led`), Pico PIO backend (800 kHz) and host mock
- `ws2812_demo` example, tested on Pico 2
- Host tests for WS2812 (3 tests registered)
- Wiring docs for MPU6050 and WS2812

## v0.3.0
- MPU6050/MPU6500 driver: variant detection, range/DLPF/sample-rate config, burst read, temperature
- MPU6050: software calibration, interrupts, motion/free-fall/zero-motion, FIFO, power modes, self-test
- MPU6050: aux I2C master and bypass mode (experimental)
- Complementary filter for pitch and roll (`edev_fusion`)
- Host mock I2C backend and `edev_delay` hook
- Host tests run with ctest (SSD1306, MPU6050)
- GitHub Actions CI

## v0.2.0
- gfx layer: canvas interface, lines, rectangles, circles
- 5x7 font, `gfx_draw_string`, `gfx_text_width`, `gfx_printf`
- 1-bit bitmap drawing and a generated icon set (`tools/make_icons.py`)
- SSD1306: contrast, invert, flip, all-pixels-on controls
- SSD1306: hardware horizontal and diagonal scrolling
- SSD1306: dirty-page tracking, `ssd1306_flush_dirty`, automatic scroll stop
- Benchmarks for flush timing
- Font table moved to `font5x7.c`; `edev_gfx` links `edev_core`

## v0.1.0
- Error codes and I2C bus interface (ops table)
- i2c_dev helper (bus + address, register read/write)
- Pico hardware I2C backend
- SSD1306 128x64 driver (init, clear, set_pixel, flush)
- SSD1306 demo example

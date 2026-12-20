# embedded-devices

![build](https://github.com/nikhilmb002/embedded-devices/actions/workflows/build.yml/badge.svg)

Portable embedded device drivers (I2C, SPI, 1-Wire and single-wire LEDs; CAN
planned) with swappable hardware backends. Drivers never include MCU headers,
so the same driver code can run on hardware, bit-banged buses, or a PC mock.

## Get started

- **Run on Pico 2.** Build and flash the [SSD1306 OLED demo](examples/ssd1306_demo/README.md).
  It cycles through shapes, text, icons, scrolling, and partial screen updates.
- **Run without hardware.** Follow the [host test commands](#testing) to test
  the drivers against simulated buses.
- **Use in your firmware.** See the [Pico SDK integration](#quick-start-pico-sdk-project)
  to select and link the drivers you need.
- **Try driver generation.** The [I2C workflow](tools/drivergen/README.md)
  drafts a register operation from a datasheet and generates C from the
  reviewed specification. Host tests cover the TI ADS1115 and NXP LM75B.
- **Reproduce an I2C session.** The [record and replay guide](docs/i2c-trace.md)
  shows how to save and compare driver sessions, simulate a bus error, and
  replay the resulting scenario on a PC.
- **Capture from Pico 2.** The [ADS1115 USB example](examples/ads1115_trace_pico/README.md)
  records a real sensor session for the trace viewer and host replay demo.
- **Capture from ESP32-S3.** The [ESP-IDF ADS1115 example](examples/ads1115_trace_esp32s3/README.md)
  runs the same capture over native USB Serial/JTAG.
- **Run a generated driver on ESP32-S3.** The [LM75B example](examples/lm75b_generated_esp32s3/README.md)
  builds a temperature reader directly from a reviewed device specification.
- **Validate a device contribution.** The [driver generator guide](tools/drivergen/README.md#validate-a-device)
  shows how to compile a reviewed spec and verify its generated driver against independent I2C and SPI fixtures.
  The [generated-driver support matrix](docs/generated-driver-support.md) links to the available evidence.

## Features (SSD1306 128x64 OLED over I2C)

- Framebuffer driver: init, clear, set_pixel, flush
- Partial update: dirty-page tracking and `ssd1306_flush_dirty`
- Graphics: lines, rectangles, circles (filled and outline)
- Text: 5x7 font, scaling, newlines, `gfx_printf`
- 1-bit bitmaps and a generated icon set
- Display controls: contrast, invert, flip, all-pixels-on, power save
- Hardware scrolling (horizontal and diagonal), with automatic stop before flush

See `docs/benchmarks.md` for measured flush timings.

## Features (MPU6050 / MPU6500 IMU over I2C)

- Chip variant detection (MPU6050 vs MPU6500 clones)
- Accel/gyro range, DLPF and sample-rate configuration
- Burst read: raw and converted data, temperature
- Software calibration (gyro bias, level accel bias)
- Interrupts, motion, free-fall and zero-motion detection
- FIFO (start, stop, count, read)
- Power modes (clock source, standby, temperature, cycle)
- Self-test
- Aux I2C master and bypass mode (experimental)
- Complementary filter for pitch and roll (`edev_fusion`)

## Features (WS2812 / WS2811 RGB LEDs, single wire)

- Single-wire LED bus layer (`bus_led`), Pico PIO backend (800 kHz) and host mock
- 8-bit RGB per LED, any strip length (caller-provided frame buffer)
- Wire order selectable (GRB, RGB, BRG, BGR, GBR, RBG)
- Global brightness, packed-color helper, 8-bit HSV to RGB

## Features (ADS1115 16-bit I2C ADC)

- 4 single-ended or differential channels
- Programmable gain amplifier (±0.256 V .. ±6.144 V)
- Data rates up to 860 SPS, single-shot and continuous modes
- Comparator with thresholds, polarity, latch and queue
- Voltage scaling helper

## Features (W25Q32 SPI NOR flash)

- SPI bus layer (`bus_spi`), Pico hardware backend and host mock/flash simulator
- JEDEC ID, unique ID, SFDP read
- Read, page program (auto page-split write), sector/block/chip erase, erase_range
- Status registers, block protect, security registers, suspend/resume
- Power-down/wake, software reset, write_verify, read-modify-write update helper

## Features (DS18B20 1-Wire temperature sensor)

- 1-Wire bus layer (`bus_onewire`), Pico GPIO backend and host simulator
- ROM read, MATCH/SKIP ROM and multi-drop search
- 9- to 12-bit resolution, raw and degree-Celsius readings
- Conversion start/wait, with parasite-power strong pull-up support
- Alarm thresholds and alarm check
- Scratchpad/EEPROM settings copy and recall
- Power-supply detection (parasite vs external)

## Architecture

```
Application
    |
gfx (shapes, text, bitmaps) -- draws through a canvas
    |
Chip drivers
  ssd1306, mpu6050, ads1115      ws2812         w25q32           ds18b20
        |                          |              |                 |
  i2c_dev + bus_i2c            bus_led      bus_spi + spi_dev  bus_onewire
        |                          |              |                 |
  Pico I2C | host mock     Pico PIO | mock  Pico SPI | mock  Pico GPIO | mock
```

## Status

| Component | Bus | Status |
|---|---|---|
| SSD1306 128x64 | I2C | experimental (tested on Pico 2) |
| gfx (shapes, text, bitmaps) | none | experimental |
| MPU6050 / MPU6500 | I2C | experimental (host-tested, tested on Pico 2) |
| Complementary filter | none | experimental |
| WS2812 / WS2811 | 1-wire (PIO) | experimental (host-tested, tested on Pico 2) |
| W25Q32 SPI NOR flash | SPI | experimental (host-tested, tested on Pico 2) |
| ADS1115 16-bit ADC | I2C | experimental (host-tested, tested on Pico 2 and ESP32-S3) |
| DS18B20 temperature sensor | 1-Wire | experimental (host-tested, tested on Pico 2) |
| TMP117 temperature sensor | I2C | experimental (host-tested, Pico 2 hardware verification pending) |
| Pico hardware I2C backend | I2C | experimental |
| ESP-IDF hardware I2C backend | I2C | experimental (host-tested, tested on ESP32-S3 with ADS1115) |
| Pico hardware SPI backend | SPI | experimental |
| Pico PIO LED backend | 1-wire (PIO) | experimental |
| Pico GPIO 1-Wire backend | 1-Wire | experimental |
| Host mock backends (I2C, SPI, LED, 1-Wire) | none | experimental |

CI runs the host test suite and builds the SSD1306 and ADS1115 demos for
Pico 2, both ADS1115 driver modes for ESP32-S3, and the generated LM75B example.

## Quick start (Pico SDK project)

```sh
git submodule add https://github.com/nikhilmb002/embedded-devices.git external/embedded-devices
```

In `CMakeLists.txt`, after `pico_sdk_init()`:

```cmake
add_subdirectory(external/embedded-devices)

target_link_libraries(my_app
    edev_backend_pico edev_ssd1306 edev_gfx)
```

This links the OLED example. Add `edev_mpu6050` to use the IMU snippet below,
`edev_backend_pico_led` and `edev_ws2812` for the LED snippet, or
`edev_backend_pico_onewire` and `edev_ds18b20` for the temperature snippet.

In your code (I2C devices):

```c
#include "edev/backends/pico/i2c_hw.h"
#include "edev/drivers/display/ssd1306.h"
#include "edev/drivers/sensor/mpu6050.h"
#include "edev/gfx/gfx.h"

static edev_i2c_bus_t bus;
static ssd1306_t      oled;
static edev_canvas_t  canvas;
static mpu6050_t      imu;

edev_pico_i2c_init(&bus, i2c0, 4, 5, 400000);
ssd1306_init(&oled, &bus, 0x3C);
ssd1306_canvas(&oled, &canvas);

gfx_draw_string(&canvas, 0, 0, "Hello", 2, true);
gfx_printf(&canvas, 0, 24, 1, true, "count=%d", 42);
ssd1306_flush(&oled);

mpu6050_data_t d;
mpu6050_init(&imu, &bus, 0x68);
mpu6050_read(&imu, &d);   /* d.ax/ay/az, d.gx/gy/gz, d.temp_c */
```

In your code (WS2812 LEDs):

```c
#include "edev/backends/pico/led_pio.h"
#include "edev/drivers/led/ws2812.h"

static edev_led_bus_t      led_bus;
static edev_pico_led_pio_t led_pio;
static ws2812_t            strip;
static uint8_t             led_frame[WS2812_FRAME_BYTES(8)];

edev_pico_led_pio_init(&led_bus, &led_pio, pio0, 16, 800000);
ws2812_init(&strip, &led_bus, led_frame, 8, WS2812_ORDER_GRB);
ws2812_set_brightness(&strip, 32);
ws2812_set_pixel(&strip, 0, 255, 0, 0);   /* LED 0 red */
ws2812_show(&strip);
```

In your code (DS18B20 temperature sensor):

```c
#include "edev/edev_delay.h"
#include "edev/backends/pico/onewire_gpio.h"
#include "edev/drivers/sensor/ds18b20.h"

static edev_onewire_bus_t      wire;
static edev_pico_onewire_gpio_t wire_gpio;
static ds18b20_t               temp;

edev_set_delay_fn(sleep_ms);              /* conversion wait uses ms delays */
edev_pico_onewire_gpio_init(&wire, &wire_gpio, 15);   /* GP15 = DQ */
ds18b20_init(&temp, &wire, NULL);         /* one sensor: SKIP ROM */

float celsius;
if (ds18b20_read_temperature(&temp, &celsius) == EDEV_OK)
    printf("%.4f C\n", celsius);
```

Notes: `gfx_printf` output is limited to 63 characters. Hardware I2C at
1 MHz is outside the SSD1306 datasheet; 400 kHz is the recommended speed.
`ws2812_show()` blocks for about 350 us after the data to latch the LEDs.
The DS18B20 data line needs a 4.7 kOhm pull-up to 3V3.

## Testing

Drivers are tested on the PC against mock buses, with no hardware attached:

```sh
cmake -S . -B build-host -G Ninja -DEDEV_BUILD_TESTS=ON
cmake --build build-host
ctest --test-dir build-host --output-on-failure
```

The same tests run on GitHub Actions for every push and pull request.
The Pico backends need the Pico SDK and are tested on hardware.

## Icons

Icons are drawn as ASCII art in `tools/icons/icons.txt` and converted to
`include/edev/gfx/icons.h` with `tools/make_icons.py`. The generated header is
committed, so users do not need Python.

## Examples and docs

- `examples/ssd1306_demo` - runs every feature in a loop
- `examples/ws2812_demo` - rainbow on a WS2812 strip
- `examples/w25q32_demo` - JEDEC ID, unique ID, erase/write/read
- `examples/ds18b20_demo` - periodic temperature readings
- `docs/wiring/` - pin tables: `pico2_ssd1306.md`, `pico2_mpu6050.md`, `pico2_ws2812.md`, `pico2_w25q32.md`, `pico2_ads1115.md`, `pico2_ds18b20.md`
- `docs/benchmarks.md` - flush timings at 400 kHz and 1 MHz
- [TMP117 wiring and first reading](docs/wiring/pico2_tmp117.md)

## Roadmap

Bit-bang I2C, SPI, CAN (MCP2515).

## License

[MIT](LICENSE)

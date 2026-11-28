# embedded-devices

![build](https://github.com/nikhilmb002/embedded-devices/actions/workflows/build.yml/badge.svg)

Portable embedded device drivers (I2C now; SPI and CAN planned) with
swappable hardware backends. Drivers never include MCU headers, so the
same driver code can run on hardware, bit-banged buses, or a PC mock.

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

## Architecture

```
Application
    |
gfx (shapes, text, bitmaps)  -- draws through a canvas
    |
Chip driver (ssd1306, mpu6050)
    |
i2c_dev (bus + address, register helpers)
    |
bus_i2c (ops table)
    |
Backend (Pico hardware I2C  |  host mock for PC tests)
```

## Status

| Component | Bus | Status |
|---|---|---|
| SSD1306 128x64 | I2C | experimental (tested on Pico 2) |
| gfx (shapes, text, bitmaps) | none | experimental |
| MPU6050 / MPU6500 | I2C | experimental (host-tested) |
| Complementary filter | none | experimental |
| Pico hardware I2C backend | I2C | experimental |
| Host mock I2C backend | none | experimental |

## Quick start (Pico SDK project)

```powershell
git submodule add https://github.com/nikhilmb002/embedded-devices.git external/embedded-devices
```

In `CMakeLists.txt`, after `pico_sdk_init()`:

```cmake
add_subdirectory(external/embedded-devices)

target_link_libraries(my_app
    pico_stdlib edev_core edev_backend_pico edev_ssd1306 edev_gfx
    edev_mpu6050 edev_fusion)
```

In your code:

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

Notes: `gfx_printf` output is limited to 63 characters. Hardware I2C at
1 MHz is outside the SSD1306 datasheet; 400 kHz is the recommended speed.

## Testing

Drivers are tested on the PC against a mock I2C bus, with no hardware attached:

```powershell
cmake -S . -B build-host -G Ninja -DEDEV_BUILD_TESTS=ON
cmake --build build-host
ctest --test-dir build-host --output-on-failure
```

The same tests run on GitHub Actions for every push and pull request.

## Icons

Icons are drawn as ASCII art in `tools/icons/icons.txt` and converted to
`include/edev/gfx/icons.h` with `tools/make_icons.py`. The generated header is
committed, so users do not need Python.

## Examples and docs

- `examples/ssd1306_demo` - runs every feature in a loop
- `docs/wiring` - pin tables
- `docs/benchmarks.md` - flush timings at 400 kHz and 1 MHz

## Roadmap

Bit-bang I2C, SPI, CAN (MCP2515).

## License

MIT
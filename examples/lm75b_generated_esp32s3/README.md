# Run a generated LM75B reader on ESP32-S3

This example generates portable C from the [reviewed NXP LM75B specification](../../tools/drivergen/specs/lm75b.json)
at build time. The ESP32-S3 reads the temperature register through the ESP-IDF
I2C adapter and prints the generated reader's Celsius value over native USB.
See the [driver generator guide](../../tools/drivergen/README.md) for how to
extract and review a specification from a PDF.

## Wire the sensor

Disconnect USB before wiring. Use an LM75B breakout with SDA and SCL pull-ups
to 3.3 V. Check the module's address jumpers or straps and set A2, A1, and A0
low for address `0x48`. Disconnect any ADS1115 wired to the same address.

| LM75B module | ESP32-S3 |
| --- | --- |
| VCC | 3V3 |
| GND | GND |
| SDA | GPIO8 |
| SCL | GPIO9 |

Connect the board's native **USB** port. The flash configuration targets a
16 MB board such as the OceanLabz ESP32-S3 DevKit-N16R8.

## Build, flash, and monitor

Activate ESP-IDF 6.1.1 and run these commands from the repository root.

```sh
idf.py -C examples/lm75b_generated_esp32s3 -B "$PWD/build-esp32/lm75b-generated" \
  -D "SDKCONFIG=$PWD/build-esp32/lm75b-generated/sdkconfig" -D IDF_TARGET=esp32s3 build
```

Close any open serial monitor. Substitute the Linux device name if the native
USB port appears somewhere other than `/dev/ttyACM0`.

```sh
(
  cd build-esp32/lm75b-generated &&
  python -m esptool --chip esp32s3 --port /dev/ttyACM0 --baud 115200 \
    --before usb-reset --after hard-reset write-flash @flash_args
)
idf.py -C examples/lm75b_generated_esp32s3 -B "$PWD/build-esp32/lm75b-generated" \
  -D "SDKCONFIG=$PWD/build-esp32/lm75b-generated/sdkconfig" -p /dev/ttyACM0 monitor
```

The firmware discards the first successful read, then logs one sample per
second. At 25 °C, for example, the output is `LM75B: 25.000 C (200 counts)`.
Cup your hand around the breakout and look for a gradual rise. Press Ctrl+]
to quit the monitor.

The build and generated-reader host tests run in CI. A physical LM75B test is
pending. See [NXP LM75B datasheet, sections 7.4.1 and 7.4.3](https://www.nxp.com/docs/en/data-sheet/LM75B.pdf)
for startup and temperature data details.

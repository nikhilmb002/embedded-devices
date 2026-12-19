# I2C ADC driver generator

This prototype generates a single-shot reader for an ADC with a 16-bit,
big-endian configuration register, an active-high ready bit, and a 16-bit
signed conversion register. The [ADS1115 specification](ads1115.json) selects
AIN0, a ±2.048 V range, and 128 samples per second. Edit it against the
[ADS1115 reference](../../docs/ads1115-reference.md) before regenerating.

From the repository root, generate the C and header files with Python 3.

```sh
python3 tools/drivergen/generate.py tools/drivergen/ads1115.json build-host/generated
```

Compile and run the independent transaction check.

```sh
cc -std=c99 -Wall -Wextra -Werror -Iinclude -Itests -Ibuild-host/generated \
  tools/drivergen/test_reader.c build-host/generated/edev_generated_ads1115.c \
  src/bus/i2c_dev.c src/bus/edev_delay.c -o build-host/generated/test_reader
build-host/generated/test_reader
```

On Pico 2, add the generated C file and include directory to an application
linked to `edev_backend_pico`. Initialize an `edev_i2c_dev_t` at address `0x48`
on the Pico I2C bus, set the `edev` delay hook to `sleep_ms`, and call
`edev_generated_ads1115_read(&dev, 100, &raw)`. Use the same wiring and
hardware checks as for the handwritten driver.

The input is a manually reviewed JSON file. PDF extraction and support for
other register layouts are future work.

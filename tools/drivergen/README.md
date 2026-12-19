# I2C ADC driver generator

This prototype generates a single-shot reader for an ADC with a 16-bit,
big-endian configuration register, an active-high ready bit, and a 16-bit
signed conversion register. The [ADS1115 specification](ads1115.json) selects
AIN0, a ±2.048 V range, and 128 samples per second. Edit it against the
[ADS1115 reference](../../docs/ads1115-reference.md) before regenerating.

## Import the TI datasheet

Install `pdftotext` (`poppler-utils` on Ubuntu and Debian) and download the
[TI ADS1115 datasheet](https://www.ti.com/lit/ds/symlink/ads1115.pdf). The importer
supports the text-based SBAS444E revision. From the repository root, run:

```sh
mkdir -p build-host
python3 -B tools/drivergen/import_ads1115.py /path/to/ads1115.pdf build-host/ads1115-draft.json
```

The importer writes a new draft and preserves any existing file at that path.
Use `sources` to check the addresses, bit positions, values, and ready polarity
against the cited PDF pages. Resolve entries in `review.issues` and fill any
unresolved `null` values from the datasheet. When you finish, save a reviewed
copy with `review.status` set to `"reviewed"` and `review.issues` set to `[]`.

```sh
python3 tools/drivergen/generate.py build-host/ads1115-reviewed.json build-host/generated
```

## Generate from the included specification

If you already have a reviewed specification, you can run the generator
directly. The repository includes one for the same ADS1115 configuration.

```sh
python3 tools/drivergen/generate.py tools/drivergen/ads1115.json build-host/generated
```

## Verify the generated code

Compile and run the independent transaction check for the configuration above.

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

The PDF importer is specific to the ADS1115 and this single-shot
configuration. Scanned PDFs and other device or document layouts require a
separate extraction workflow.

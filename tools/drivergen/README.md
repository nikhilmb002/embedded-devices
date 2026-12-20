# Driver generator

The generic workflow produces portable C from reviewed I2C and SPI
specifications. Start with a device datasheet and describe the operation you
want. For register-based I2C devices, the PDF extraction workflow can draft
the specification.

## Extract a draft from a PDF

Install Python 3.9 or later and `pdftotext` (`poppler-utils` on Ubuntu and
Debian). Download a text-based datasheet and identify the PDF pages that cover
the device address, register, bus transaction, and output units. Use page
numbers shown in the PDF viewer, counting the first page as 1.

For example, download the [NXP LM75B datasheet](https://www.nxp.com/docs/en/data-sheet/LM75B.pdf)
and run this command from the repository root. Replace `/path/to/LM75B.pdf`
with the file you downloaded.

```sh
mkdir -p build-host
python3 -B tools/drivergen/extract_i2c.py /path/to/LM75B.pdf build-host/lm75b-prompt.txt \
  --name lm75b \
  --operation "Read temperature in degC at 0x48 after the first reading is discarded" \
  --pages 7-9,13,15 --prompt-only
```

Give the prompt to a model of your choice and save its JSON response as
`build-host/lm75b-response.json`. Then import the response for review.

```sh
python3 -B tools/drivergen/extract_i2c.py /path/to/LM75B.pdf build-host/lm75b-draft.json \
  --name lm75b \
  --operation "Read temperature in degC at 0x48 after the first reading is discarded" \
  --pages 7-9,13,15 --response build-host/lm75b-response.json
```

You can also combine extraction and import by replacing `--response ...`
with `--extractor COMMAND [ARGS...]` as the last option. The command receives
the prompt on standard input and must return a single JSON object on standard
output. For a local [Ollama model](https://docs.ollama.com/), the option is
`--extractor ollama run YOUR_MODEL --format json --hidethinking --nowordwrap`.
Model output quality varies. Use a model that can follow the required format
and read the selected pages together. With a hosted model, use only documents
you are allowed to share with that service.

## Review, generate, and test

Review the values and citations against the PDF, resolve `review.issues`,
and check any startup assumptions under `notes`. Save a reviewed copy with
`review.status` set to `"reviewed"` and `review.issues` set to `[]`.
The generator requires the reviewed status and validates the operation before
writing C. An independent bus transaction test is still needed to check its
behavior.

```sh
python3 -B tools/drivergen/generate.py build-host/lm75b-reviewed.json build-host/generic
```

The `edev-i2c-v1` format supports a 7-bit device address, optional byte writes
and bounded register polls, and one final register read. Reads use a one-byte
pointer and a repeated start. Register values may be 1–4 bytes, big- or
little-endian, and the result may be a signed or unsigned bit field. The C
interface returns raw counts in an `int64_t` and supplies a scale function
and a default-address macro. The application selects the bus backend and
supplies the device handle. Callers using polling on hardware must install
the platform delay hook.

Specifications can add a `registers` list for the
[trace viewer](../../docs/i2c-trace.md#inspect-and-compare-captures). Each
entry gives a one-byte register pointer in `address`, a datasheet `name`,
and 1-based PDF `pages`. These labels do not change the generated C.

The checked examples are the [TI ADS1115](specs/ads1115.json) single-shot
conversion and the [NXP LM75B](specs/lm75b.json) temperature read. Generate
both into the same output directory and run the independent host test:

```sh
python3 -B tools/drivergen/generate.py tools/drivergen/specs/ads1115.json build-host/generic
python3 -B tools/drivergen/generate.py tools/drivergen/specs/lm75b.json build-host/generic
cc -std=c99 -Wall -Wextra -Werror -Iinclude -Itests -Ibuild-host/generic \
  tools/drivergen/test_i2c_reader.c build-host/generic/edev_generated_ads1115.c \
  build-host/generic/edev_generated_lm75b.c src/bus/i2c_dev.c src/bus/edev_delay.c \
  -o build-host/generic/test_i2c_reader
build-host/generic/test_i2c_reader
```

The [ESP32-S3 LM75B example](../../examples/lm75b_generated_esp32s3/README.md)
generates the same LM75B reader during the firmware build and runs it over
hardware I2C.

## Validate a device

Run the host workflow with Python 3.9+ and a C99 compiler.

```sh
python3 -B tools/drivergen/validate.py tools/drivergen/specs/mpu6050.json
```

Supply `--fixtures path/to/fixtures.json` for a new spec, or put a fixture
with the same filename under the adjacent `fixtures/` directory. Write the
fixture independently from the datasheet or observed transfers. Each case
sets a polling budget (`timeout_ms`), exact `transactions`, and an
`expected` result. A scalar expectation is a raw integer or an object with
`raw` and `scaled`. A burst expectation maps field names to raw integers.
Each transfer supplies `address`, `op` (`read` or `write`), `nostop`,
`result`, `bytes`, and `length`. See the [ADS1115 fixture](fixtures/ads1115.json)
and [MPU6050 fixture](fixtures/mpu6050.json) for complete examples.
Use `expected_error` in place of `expected` for a NACK, timeout, or I/O error case.
The validation checks that a failed read also preserves the caller's output.

The command validates the reviewed spec, generates and compiles the C, and
replays its transactions against the fixture. Failures identify the stage and,
for replay differences, the fixture case and transaction or output field.
Use `--cc` or the `CC` environment variable to select the host compiler.
Use `--output` to keep the C and header after validation passes.

## Generate and validate SPI reads

Run the complete W25Q32JV workflow from the repository root:

```sh
python3 -B tools/drivergen/validate.py tools/drivergen/specs/w25q32.json \
  --output build-host/generated-spi
```

The command generates and compiles JEDEC ID, Status Register 1, and Fast Read
functions. It checks the generated transactions against independent byte and
chip-select fixtures, compares the generated and handwritten drivers on the
same flash simulator, and saves the C and header after both checks pass.

`edev-spi-v1` defines each read with an opcode, optional one- to four-byte
address and exclusive address limit, a byte-aligned dummy cycle count, and a
fixed or caller-supplied response length. A read holds active-low chip select
through the command, address, dummy clocks, and response. The caller supplies
a configured SPI device and the response buffer. The generator fills each
dummy byte with `0xFF`. The W25Q32JV command layouts come from the
[Winbond W25Q32JV Rev. I datasheet](https://media.digikey.com/pdf/Data%20Sheets/Winbond%20PDFs/W25Q32JV_RevI_5-4-21.pdf).

Use the [reviewed SPI spec](specs/w25q32.json) and [independent fixture](fixtures/w25q32.json)
as examples. A fixture specifies the operation, chip-select line, address or
`null`, transmitted header bytes, received bytes, and an optional failure
phase (`assert`, `write`, `read`, `release`, or `null` for success). Submitting
a new SPI device requires at least one successful fixture per operation.
The optional simulator field selects a comparison supported by the repository.

## Decode a multi-field burst

`edev-i2c-v2` supports a final `burst` step after optional writes and polls.
It writes a one-byte register pointer and reads up to 32 bytes in one transfer
with a repeated START. Each field specifies its byte offset, width (1–4 bytes),
byte order, bit slice, signedness, and PDF citations. The generated read
function returns a typed sample with named raw integer fields.

Use `extract_i2c.py --burst` with the normal PDF extraction options to draft a
burst specification. The [MPU6050 example](specs/mpu6050.json) decodes the
accelerometer, temperature, and gyroscope fields from a single 14-byte read.
The application must wake and configure the device before using the reader.
[TDK InvenSense register map](https://invensense.tdk.com/wp-content/uploads/2015/02/MPU-6000-Register-Map.pdf)

## ADS1115-specific workflow

The original deterministic importer and its [ADS1115 specification](ads1115.json)
remain available. They select AIN0, a ±2.048 V range, and 128 samples per second.
See the [ADS1115 reference](../../docs/ads1115-reference.md) for the expected
transactions.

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

### Generate from the included ADS1115 specification

If you already have a reviewed specification, you can run the generator
directly. The repository includes one for the same ADS1115 configuration.

```sh
python3 tools/drivergen/generate.py tools/drivergen/ads1115.json build-host/generated
```

### Verify the ADS1115-specific output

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

# ADS1115 driver reference

This example reads AIN0 in single-shot mode at 128 samples per second using the
±2.048 V range. The [TI ADS111x datasheet, SBAS444E](https://www.ti.com/lit/ds/symlink/ads1115.pdf)
covers address selection and transactions in section 7.5. Sections 8.1.1
through 8.1.3 cover the address pointer, conversion, and configuration registers.

| Operation at address `0x48` | Expected bus data |
|---|---|
| Start conversion | Write `01 C5 83` and issue STOP |
| Poll for completion | Write `01`, repeated START, read two bytes, STOP. Ready when the first byte has bit 7 set. |
| Read conversion | Write `00`, repeated START, read two bytes, STOP. Decode a signed 16-bit value, high byte first. |

The configuration word `0xC583` sets OS to 1, MUX to 4, PGA to 2, MODE to 1,
DR to 4, and COMP_QUE to 3. Comparator mode, polarity, and latch fields are zero.
For example, conversion bytes `12 34` give 4660 counts or 0.29125 V at this gain.

## Check the implementation

- The [C driver](../src/drivers/adc/ads1115.c) caches the configuration, sends the
  start command, polls for readiness, and reads the conversion. The
  [I2C register helper](../src/bus/i2c_dev.c) preserves the repeated start.
- The [host test](../tests/test_ads1115.c) checks the literal configuration
  bytes, conversion decoding, and propagation of a bus NACK.
- On a Pico 2, follow the [wiring guide](wiring/pico2_ads1115.md). With AIN0
  connected to GND, expect a reading near zero. Repeat with a known voltage
  within the configured range and compare counts using
  `volts = counts * 2.048 / 32768`. Set the library's delay hook to `sleep_ms`
  before calling `ads1115_read_channel`.

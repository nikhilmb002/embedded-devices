# Generated driver support

| Device | Reviewed spec | Independent host fixture | Firmware build | Bench evidence |
| --- | --- | --- | --- | --- |
| TI ADS1115 | [Single-shot AIN0](../tools/drivergen/specs/ads1115.json) | [Configuration, polling and signed conversion](../tools/drivergen/fixtures/ads1115.json) | [ESP32-S3, generated and handwritten modes](../examples/ads1115_trace_esp32s3/README.md) | [Pico 2 and ESP32-S3 traces](../tests/fixtures/ads1115/README.md) recorded with the handwritten driver and replayed with both drivers |
| NXP LM75B | [Temperature register](../tools/drivergen/specs/lm75b.json) | [Positive and negative samples](../tools/drivergen/fixtures/lm75b.json) | [ESP32-S3, generated reader](../examples/lm75b_generated_esp32s3/README.md) | Pending |
| TDK InvenSense MPU6050 | [Raw motion burst](../tools/drivergen/specs/mpu6050.json) | [Seven signed measurements from one read](../tools/drivergen/fixtures/mpu6050.json) | Host executable | Generated reader verified against a synthetic transaction fixture |
| Winbond W25Q32JV | [Read-only SPI operations](../tools/drivergen/specs/w25q32.json) | [Command, address, dummy clocks, and chip select](../tools/drivergen/fixtures/w25q32.json) | Host executable | Generated and handwritten drivers compared on the same flash simulator |

The [GitHub build workflow](../.github/workflows/build.yml) runs the reviewed
spec fixtures, replays the checked-in captures, and uploads the firmware builds.
The [device contribution command](../tools/drivergen/README.md#validate-a-device)
uses the same compiler and replay checks locally.

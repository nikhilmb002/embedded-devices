# ADS1115 traces captured on hardware

Both captures used an ADS1115 powered at 3.3 V, with a shared ground, ADDR
tied to ground for address `0x48`, and AIN0 grounded. The firmware captures
a single-ended AIN0 conversion at the ±2.048 V gain setting.

| Capture | Board and firmware | SDA / SCL | Transactions | AIN0 |
| --- | --- | --- | ---: | ---: |
| [pico2-grounded.ei2](pico2-grounded.ei2) | Raspberry Pi Pico 2, v0.11.1 | GP4 / GP5 | 19 | −5 counts |
| [esp32s3-grounded.ei2](esp32s3-grounded.ei2) | OceanLabz ESP32-S3 DevKit-N16R8, v0.12.0 firmware | GPIO8 / GPIO9 | 27 | −7 counts |

The files are the original EI21 exports from the
[Pico 2](../../../examples/ads1115_trace_pico/README.md) and
[ESP32-S3](../../../examples/ads1115_trace_esp32s3/README.md) capture examples.
The firmware polls the ADS1115 until conversion completes, so the number of
status polls can vary between new captures.

After building with `-DEDEV_BUILD_TESTS=ON`, replay both fixtures with:

```sh
ctest --test-dir build-host -R 'i2c_trace_replay_(generated_)?(pico2|esp32s3)$' --output-on-failure
```

The host tests replay each recording with both drivers. The generated path
first consumes the handwritten driver's configuration read, then checks the
generated conversion against every remaining transaction and the recorded count.

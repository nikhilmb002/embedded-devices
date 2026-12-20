# Capture an ADS1115 trace on Pico 2

This firmware runs one ADS1115 single-shot conversion when it receives
`c` over USB serial. It prints the sample or driver error and sends the
complete I2C trace as one `EDEV_EI21=` hex line. The Pico and host examples
share the same sampling routine, including its 100 ms readiness limit.

## Connect and flash

Use the [ADS1115 wiring guide](../../docs/wiring/pico2_ads1115.md). The Pico 2
uses GP4 for SDA and GP5 for SCL, with a shared GND and the ADS1115 powered
at 3.3 V. Set its address to `0x48`. Jumper AIN0 to the ADS1115 GND for
the first test. The Pico's USB cable supplies the serial connection.

Download the `ads1115-trace-pico2` artifact from a GitHub Actions run or build
it from the repository root with Pico SDK 2.3.1 and its TinyUSB submodule:

```sh
cmake -S examples/ads1115_trace_pico -B build-pico/ads1115-trace -G Ninja \
  -DPICO_BOARD=pico2 -DPICO_SDK_PATH="$PWD/../pico-sdk"
cmake --build build-pico/ads1115-trace --target ads1115_trace_pico
```

Hold BOOTSEL while connecting USB. Copy
`build-pico/ads1115-trace/ads1115_trace_pico.uf2` onto the RP2350 drive. Once
the board reboots, identify the new USB serial device, commonly `/dev/ttyACM0`
on Linux.

## Capture and replay

Build the host demo, then run the capture tool from the repository root.
The `--port` mode requires pyserial (`python3-serial` on Ubuntu/Debian).
Close any serial monitor attached to that port first.

```sh
cmake -S . -B build-host -G Ninja -DEDEV_BUILD_TESTS=ON
cmake --build build-host --target i2c_trace_demo
python3 tools/capture_i2c_trace.py --port /dev/ttyACM0 build-host/pico-ads1115.ei2
build-host/examples/i2c_trace_demo/i2c_trace_demo replay build-host/pico-ads1115.ei2
```

Use the actual port name on your machine and a new output filename for each
capture. If the port belongs to the `dialout` group and access is denied,
log in as a member of that group. The capture tool keeps an existing output
file intact.

If you prefer a serial monitor, open the Pico port at 115200 baud and press
`c`. Save the terminal output to a log, including the entire hex line, then
run `python3 tools/capture_i2c_trace.py --log capture.log build-host/pico-ads1115.ei2`.
This mode uses only Python's standard library.

A healthy grounded AIN0 should replay with counts close to zero. Load the same
file in the [trace viewer](../../tools/trace-viewer/index.html) with the
[reviewed ADS1115 specification](../../tools/drivergen/specs/ads1115.json)
to see the configuration write and conversion reads. A real session can
contain more status polls than the seven-transaction simulation.

One Pico 2 bench capture with AIN0 grounded recorded 19 transactions and
replayed the same result of -5 counts (about -0.31 mV).

If the firmware reports a driver error, it still exports the completed
transactions. Use `replay TRACE_FILE nack`, `timeout`, or `io` if you expect
that specific error. Replay also checks that the driver consumed the entire
trace. See the [record and replay guide](../../docs/i2c-trace.md) for details.

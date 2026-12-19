# Record and replay I2C transactions

The recorder wraps an existing `edev_i2c_bus_t`. Your driver receives the
wrapped bus and runs normally. The recorder saves the address, direction,
length, repeated-start behavior, payload and result for each transaction.
Replay uses those transactions as a software bus, so you can rerun the
driver on a PC with a saved session.

## Try the ADS1115 example

Build the host tests from the repository root, then record and replay an
ADS1115 single-shot sample with the included simulated device.

```sh
cmake -S . -B build-host -G Ninja -DEDEV_BUILD_TESTS=ON
cmake --build build-host
build-host/examples/i2c_trace_demo/i2c_trace_demo record build-host/ads1115.ei2
build-host/examples/i2c_trace_demo/i2c_trace_demo replay build-host/ads1115.ei2
```

Both commands print seven transactions and the same sample of 26000 counts.
The replay command opens the file and runs the same handwritten ADS1115
driver calls. A session from a Pico running those calls can replace the
simulated recording.

## Capture on a board

Link `edev_i2c_trace` and include `edev/trace/i2c_trace.h`. Initialize your
usual hardware bus, wrap it, and pass the wrapper to the driver before any
device initialization.

```c
static edev_i2c_trace_entry_t entries[16];
static uint8_t payload[64];
static edev_i2c_trace_t trace;
static edev_i2c_recorder_t recorder;
static edev_i2c_bus_t recorded_bus;

/* hardware_bus is an initialized edev_i2c_bus_t. */
int result = edev_i2c_trace_init(&trace, entries, 16, payload, sizeof payload);
if (result == EDEV_OK)
    result = edev_i2c_record_init(&recorded_bus, &recorder, &hardware_bus, &trace);
/* On success, initialize and call the device driver with &recorded_bus. */
```

After the capture, call `edev_i2c_trace_encode(&trace, NULL, 0, &size)` to get
the buffer size. Encode into a separate buffer and send the resulting bytes
over a serial connection or store them on the board. If your console is text
only, send each byte with `printf("%02x", (unsigned)encoded[i])` followed by
one newline after the last byte. Save that line on the PC in
`build-host/ads1115.hex` and run:

```sh
xxd -r -p build-host/ads1115.hex > build-host/ads1115.ei2
build-host/examples/i2c_trace_demo/i2c_trace_demo replay build-host/ads1115.ei2
```

For this particular replay command, capture `ads1115_init` followed by one
`ads1115_read_channel` at address `0x48`, on AIN0 at ±2.048 V and 128 SPS.
Set the platform delay hook to `sleep_ms` on Pico 2 before sampling. A real
ADC can require several status polls before the conversion is ready. Increase
the entry and payload buffers if capture overflows, and keep only the encoded
hex line in the file. The host demo accepts traces up to 16 entries, 64 payload
bytes, and 256 encoded bytes. Increase its buffers if your session is larger.

## Replay contract

- The order, address, direction, byte count, STOP flag and written bytes
  must match. Inspect `replay.next` for the first unconsumed transaction.
  Call `edev_i2c_replay_finished` to verify that every entry was consumed.
- Expected bus failures are replayed and consumed. A mismatch is sticky
  and returns `EDEV_ERR_IO`. The `mismatch` field distinguishes a mismatch
  from a recorded `EDEV_ERR_IO`. Failed reads leave the destination untouched.
- Capture uses caller-owned storage and allocates no memory. If it fills,
  the recorder preserves the original bus result and latches `trace.overflow`.
  Start a new capture with more space to get an exportable session.
- Serialize access to a recorder. The trace records transaction order and
  results. It does not record electrical signals, timing, or input from
  interrupts and other peripherals.

## Portable format

The file begins with the four ASCII bytes `EI21` and a little-endian
unsigned 32-bit entry count. Each record then contains a one-byte flags
field (bit 0 means read, bit 1 means no STOP), one address byte, a
little-endian signed 32-bit result, and a little-endian unsigned 32-bit
requested length. The payload follows for writes and successful reads.
Failed reads have zero payload bytes. There is no native struct padding or
pointer data in the file.

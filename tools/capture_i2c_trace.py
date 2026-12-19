"""Save an EI21 trace from the Pico ADS1115 capture firmware."""

import argparse
import binascii
import math
import struct
import sys
import time
from pathlib import Path


PREFIX = b"EDEV_EI21="
MAX_TRACE = 4096
MAX_LINE = len(PREFIX) + 2 * MAX_TRACE + 2
ENTRY_HEADER = struct.Struct("<BBiI")


def decode_frame(line):
    if not line.startswith(PREFIX):
        return None
    payload = line[len(PREFIX):].rstrip(b"\r\n")
    if len(payload) > 2 * MAX_TRACE:
        raise ValueError("USB trace frame exceeds the supported capture size")
    try:
        trace = binascii.unhexlify(payload)
    except binascii.Error as error:
        raise ValueError("USB trace frame contains invalid hex data") from error

    if len(trace) < 8 or trace[:4] != b"EI21":
        raise ValueError("USB trace frame does not contain an EI21 header")
    count = int.from_bytes(trace[4:8], "little")
    if count > (len(trace) - 8) // ENTRY_HEADER.size:
        raise ValueError("USB trace frame is incomplete")
    cursor = 8
    for _ in range(count):
        if len(trace) - cursor < ENTRY_HEADER.size:
            raise ValueError("USB trace frame has an incomplete transaction header")
        flags, _address, result, length = ENTRY_HEADER.unpack_from(trace, cursor)
        if flags > 3 or length == 0:
            raise ValueError("USB trace frame has an invalid transaction header")
        payload_length = 0 if flags & 1 and result != 0 else length
        cursor += ENTRY_HEADER.size + payload_length
        if cursor > len(trace):
            raise ValueError("USB trace frame has an incomplete transaction payload")
    if cursor != len(trace):
        raise ValueError("USB trace frame contains trailing data")
    return trace


def capture_from_log(stream):
    for line in stream:
        trace = decode_frame(line)
        if trace is not None:
            return trace
    raise ValueError("no EDEV_EI21 capture found in the serial log")


def capture_from_port(device, timeout):
    try:
        import serial
    except ImportError as error:
        raise ValueError("install pyserial to use --port, or use --log with a saved serial log") from error

    try:
        with serial.Serial(device, baudrate=115200, timeout=0.2, write_timeout=1) as port:
            port.reset_input_buffer()
            port.write(b"c")
            deadline = time.monotonic() + timeout
            pending = bytearray()
            last_status = None
            while time.monotonic() < deadline:
                pending.extend(port.read(256))
                while b"\n" in pending:
                    line, _, pending = pending.partition(b"\n")
                    trace = decode_frame(line)
                    if trace is not None:
                        return trace
                    if line.startswith(b"ADS1115") or line.startswith(b"Pico"):
                        last_status = bytes(line[:160]).rstrip(b"\r")
                if len(pending) > MAX_LINE:
                    raise ValueError("USB serial line exceeds the supported capture size")
    except serial.SerialException as error:
        raise ValueError(f"cannot read {device}: {error}") from error

    detail = f" Last device status: {last_status.decode('utf-8', errors='replace')!r}." if last_status else ""
    raise ValueError(f"no complete capture received from {device}.{detail}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--port", help="Pico USB serial device, for example /dev/ttyACM0")
    source.add_argument("--log", help="serial log file, or - for standard input")
    parser.add_argument("--timeout", type=float, default=10, help="serial capture timeout in seconds")
    parser.add_argument("output", type=Path, help="new .ei2 file")
    args = parser.parse_args()

    if not math.isfinite(args.timeout) or args.timeout <= 0:
        parser.error("--timeout must be a positive finite number")
    try:
        if args.output.exists():
            raise FileExistsError(f"{args.output} already exists")
        if args.port:
            trace = capture_from_port(args.port, args.timeout)
        elif args.log == "-":
            trace = capture_from_log(sys.stdin.buffer)
        else:
            with Path(args.log).open("rb") as log:
                trace = capture_from_log(log)
        with args.output.open("xb") as output:
            output.write(trace)
    except (OSError, ValueError) as error:
        parser.exit(1, f"trace capture: {error}\n")

    count = int.from_bytes(trace[4:8], "little")
    print(f"Saved {count} transactions ({len(trace)} bytes) to {args.output}")


if __name__ == "__main__":
    main()

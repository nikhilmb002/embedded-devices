import io
import os
import struct
import subprocess
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import MagicMock, patch

from capture_i2c_trace import PREFIX, capture_from_log, capture_from_port, decode_frame


def packet(flags, result, length, payload):
    return struct.pack("<BBiI", flags, 0x48, result, length) + payload


def trace_file(packets):
    return struct.pack("<4sI", b"EI21", len(packets)) + b"".join(packets)


def frame(trace):
    return PREFIX + trace.hex().encode("ascii") + b"\r\n"


class CaptureToolTest(unittest.TestCase):
    def test_extracts_bus_error_from_serial_log(self):
        trace = trace_file([packet(1, -1, 2, b"")])
        log = io.BytesIO(b"ADS1115 returned -1\r\n" + frame(trace))
        self.assertEqual(capture_from_log(log), trace)

    def test_validates_hex_and_binary_boundaries(self):
        trace = trace_file([packet(1, 0, 2, b"\x12\x34")])
        for line, reason in (
            (PREFIX + b"no hex\n", "invalid hex"),
            (frame(trace[:-1]), "incomplete transaction payload"),
            (frame(trace + b"\x00"), "trailing data"),
            (frame(trace_file([packet(4, 0, 1, b"\x00")])), "invalid transaction header"),
        ):
            with self.subTest(reason=reason), self.assertRaisesRegex(ValueError, reason):
                decode_frame(line)
        with self.assertRaisesRegex(ValueError, "no EDEV_EI21"):
            capture_from_log(io.BytesIO(b"Pico booted\n"))

    def test_requests_one_capture_and_assembles_a_split_frame(self):
        trace = trace_file([packet(1, 0, 2, b"\x12\x34")])
        serial = SimpleNamespace(Serial=MagicMock(), SerialException=OSError)
        port = serial.Serial.return_value.__enter__.return_value
        wire = frame(trace)
        port.read.side_effect = [b"ADS1115 AIN0: 4660 counts\r\nEDEV_", wire[5:25], wire[25:]]
        with patch.dict("sys.modules", {"serial": serial}):
            self.assertEqual(capture_from_port("/dev/ttyACM0", 1), trace)
        port.reset_input_buffer.assert_called_once()
        port.write.assert_called_once_with(b"c")

    @unittest.skipUnless(os.getenv("EDEV_TRACE_DEMO"), "needs the built host demo")
    def test_replays_a_capture_that_polls_until_the_hardware_deadline(self):
        init = [packet(2, 0, 1, b"\x01"), packet(1, 0, 2, b"\x80\x00")]
        trigger = [packet(0, 0, 3, b"\x01\xc5\x83")]
        busy = [packet(2, 0, 1, b"\x01"), packet(1, 0, 2, b"\x45\x83")]
        ready = [packet(2, 0, 1, b"\x01"), packet(1, 0, 2, b"\xc5\x83")]
        conversion = [packet(2, 0, 1, b"\x00"), packet(1, 0, 2, b"\x65\x90")]
        with tempfile.TemporaryDirectory() as directory:
            capture = Path(directory) / "pico.ei2"
            for packets, expected, message in (
                (init + trigger + 99 * busy + ready + conversion, [], "205 transactions"),
                (init + trigger + 100 * busy, ["timeout"], "203 transactions"),
            ):
                trace = capture_from_log(io.BytesIO(frame(trace_file(packets))))
                capture.write_bytes(trace)
                stdout = subprocess.check_output(
                    [os.environ["EDEV_TRACE_DEMO"], "replay", str(capture), *expected], text=True
                )
                self.assertIn(message, stdout)


if __name__ == "__main__":
    unittest.main()

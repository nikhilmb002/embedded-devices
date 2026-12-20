import json
import unittest
from pathlib import Path

from spi_spec import render
from spi_validation import fixture_plan


HERE = Path(__file__).resolve().parent


class SpiSpecTest(unittest.TestCase):
    def setUp(self):
        self.spec = json.loads((HERE / "specs/w25q32.json").read_text(encoding="utf-8"))
        self.fixture = json.loads((HERE / "fixtures/w25q32.json").read_text(encoding="utf-8"))

    def test_address_byte_order_and_dummy_clocks(self):
        _, output = render(self.spec)
        self.assertIn("0x0B, (uint8_t)(address >> 16), (uint8_t)(address >> 8), (uint8_t)address, 0xFF",
                      output["c"])
        self.spec["operations"][2]["address"]["byte_order"] = "little"
        _, output = render(self.spec)
        self.assertIn("0x0B, (uint8_t)address, (uint8_t)(address >> 8), (uint8_t)(address >> 16), 0xFF",
                      output["c"])

    def test_rejects_invalid_framing(self):
        fast_read = self.spec["operations"][2]
        fast_read["dummy_cycles"] = 7
        with self.assertRaisesRegex(ValueError, "multiple of 8"):
            render(self.spec)
        fast_read["dummy_cycles"] = 8
        fast_read["address"]["limit"] = 0x1000001
        with self.assertRaisesRegex(ValueError, "exclusive address limit"):
            render(self.spec)
        fast_read["address"]["limit"] = 0x400000
        self.spec["chip_select"] = "per-transfer"
        with self.assertRaisesRegex(ValueError, "active-low-per-operation"):
            render(self.spec)

    def test_requires_review_and_success_fixture_per_operation(self):
        self.spec["review"]["status"] = "draft"
        with self.assertRaisesRegex(ValueError, "complete the PDF specification review"):
            render(self.spec)
        self.spec["review"]["status"] = "reviewed"
        driver, _ = render(self.spec)
        self.fixture["cases"] = [case for case in self.fixture["cases"] if case["operation"] != "fast_read"]
        with self.assertRaisesRegex(ValueError, "successful case for: fast_read"):
            fixture_plan(self.spec, driver, self.fixture)


if __name__ == "__main__":
    unittest.main()

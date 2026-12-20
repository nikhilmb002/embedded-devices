import json
import unittest
from pathlib import Path
from unittest.mock import patch

from extract_i2c import extraction_prompt, pdf_pages, review_draft, selected_pages
from i2c_spec import BURST_FORMAT, render


SPECS = Path(__file__).with_name("specs")


class GenericI2CTest(unittest.TestCase):
    def test_extracts_only_selected_pdf_pages(self):
        with patch("extract_i2c.subprocess.run") as run:
            run.return_value.stdout = "Address\fSkip\fRegisters\f"
            pages = pdf_pages(Path("sensor.pdf"), "1,3")
        self.assertEqual(pages, {1: "Address", 3: "Registers"})
        prompt = extraction_prompt("sensor", "Read temperature", pages)
        self.assertIn("--- PDF PAGE 1 ---\nAddress", prompt)
        self.assertIn("--- PDF PAGE 3 ---\nRegisters", prompt)
        self.assertNotIn("Skip", prompt)
        with self.assertRaisesRegex(ValueError, "page selection"):
            selected_pages(pages={1: "", 2: ""}, selection="3")

    def test_model_cannot_review_either_device(self):
        for name, pages in (("ads1115", (15, 20, 21, 24, 25, 26)), ("lm75b", (7, 8, 9, 15))):
            with self.subTest(name=name):
                response = (SPECS / f"{name}.json").read_text(encoding="utf-8")
                spec = review_draft(response, name, pages)
                self.assertEqual(spec["review"], {"status": "draft", "issues": []})
                with self.assertRaisesRegex(ValueError, "complete the PDF specification review"):
                    render(spec)
                spec["review"]["status"] = "reviewed"
                self.assertEqual(render(spec), render(json.loads(response)))

    def test_citations_outside_selected_pdf_pages_are_flagged(self):
        response = (SPECS / "lm75b.json").read_text(encoding="utf-8")
        spec = review_draft(response, "lm75b", (7, 8, 9))
        self.assertIn("outside the supplied pages", spec["review"]["issues"][0])

    def test_register_names_are_optional_metadata_and_require_unique_addresses(self):
        spec = json.loads((SPECS / "ads1115.json").read_text(encoding="utf-8"))
        with_names = render(spec)
        registers = spec.pop("registers")
        self.assertEqual(render(spec), with_names)
        spec["registers"] = [registers[0], registers[0]]
        with self.assertRaisesRegex(ValueError, "more than one name"):
            render(spec)

    def test_burst_review_and_bounds(self):
        response = (SPECS / "mpu6050.json").read_text(encoding="utf-8")
        pages = {page: "register description" for page in (29, 30, 31, 40, 45)}
        prompt = extraction_prompt("mpu6050", "Read raw motion data", pages, burst=True)
        self.assertIn(BURST_FORMAT, prompt)
        self.assertNotIn('"scale"', prompt)
        draft = review_draft(response, "mpu6050", pages, BURST_FORMAT)
        self.assertEqual(draft["review"], {"status": "draft", "issues": []})
        draft["review"]["status"] = "reviewed"
        _, files = render(draft)
        self.assertIn("uint8_t bytes[14]", files["c"])
        self.assertIn("int64_t gyro_z;", files["h"])
        last = draft["steps"][-1]["fields"][-1]
        last["offset"] = 13
        with self.assertRaisesRegex(ValueError, "gyro_z width"):
            render(draft)
        last["offset"] = 12
        last["name"] = "accel_x"
        with self.assertRaisesRegex(ValueError, "duplicate burst field"):
            render(draft)
        last["name"] = "int"
        with self.assertRaisesRegex(ValueError, "reserved in C"):
            render(draft)

    def test_unresolved_or_invalid_cannot_generate(self):
        response = (SPECS / "ads1115.json").read_text(encoding="utf-8")
        spec = json.loads(response)
        spec["steps"][0]["bytes"][0] = None
        spec["review"]["issues"] = ["Config register pointer could not be extracted."]
        draft = review_draft(json.dumps(spec), "ads1115", range(1, 27))
        self.assertEqual(len(draft["review"]["issues"]), 2)
        draft["review"]["status"] = "reviewed"
        with self.assertRaisesRegex(ValueError, "step 1 byte"):
            render(draft)


if __name__ == "__main__":
    unittest.main()

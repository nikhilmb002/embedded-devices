import json
import unittest
from pathlib import Path

from generate import substitutions
from import_ads1115 import draft_spec


# Synthetic layout with a page break inside the configuration table.
LAYOUT = (
    "ADS1115 SBAS444E\f"
    "8.1.2 Conversion Register (P[1:0] = 00b)\f"
    "8.1.3 Config Register (P[1:0] = 01b)\n"
    "Table 8-3. Config Register Field Descriptions\n"
    "15 OS R/W\n"
    "1b : Start a single conversion\n"
    "1b : Device is not currently performing a conversion\n"
    "14:12 MUX[2:0] R/W 100b : AINP = AIN0 and AINN = GND\f"
    "Table 8-3. Config Register Field Descriptions (continued)\n"
    "010b : FSR = ±2.048V\n"
    "11:9 PGA[2:0] R/W\n"
    "8 MODE R/W 1b : Single-shot mode\n"
    "7:5 DR[2:0] R/W 100b : 128SPS\n"
    "4 COMP_MODE R/W 0b : Traditional comparator\n"
    "3 COMP_POL R/W 0b : Active low\n"
    "2 COMP_LAT R/W 0b : Nonlatching comparator\n"
    "1:0 COMP_QUE[1:0] R/W 11b : Disable comparator\n"
)


class ImportAds1115Test(unittest.TestCase):
    def test_import_requires_review_then_matches_existing_specification(self):
        spec = draft_spec(LAYOUT)
        self.assertEqual(spec["review"], {"status": "draft", "issues": []})
        self.assertEqual(spec["sources"]["result_register"]["pdf_page"], 2)
        self.assertEqual(spec["sources"]["config_fields.PGA.value"]["pdf_page"], 4)
        with self.assertRaisesRegex(ValueError, "complete the PDF specification review"):
            substitutions(spec)
        spec["review"]["status"] = "reviewed"
        reference = json.loads(Path(__file__).with_name("ads1115.json").read_text(encoding="utf-8"))
        self.assertEqual(substitutions(spec), substitutions(reference))

    def test_ambiguous_or_missing_option_remains_unresolved(self):
        layout = LAYOUT.replace("128SPS", "64SPS")
        layout += "1b : Active low\n"
        spec = draft_spec(layout)
        self.assertIsNone(spec["config_fields"]["DR"]["value"])
        self.assertIsNone(spec["config_fields"]["COMP_POL"]["value"])
        self.assertEqual(len(spec["review"]["issues"]), 2)
        spec["review"]["status"] = "reviewed"
        with self.assertRaisesRegex(ValueError, "resolve its issues"):
            substitutions(spec)

    def test_rejects_unsupported_revision(self):
        with self.assertRaisesRegex(ValueError, "revision SBAS444E"):
            draft_spec(LAYOUT.replace("SBAS444E", "SBAS444D"))


if __name__ == "__main__":
    unittest.main()

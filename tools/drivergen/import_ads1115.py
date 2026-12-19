"""Extract a draft ADS1115 single-shot specification from TI SBAS444E."""

import argparse
import json
import re
import subprocess
from pathlib import Path


FIELD_OPTIONS = {
    "OS": r"Start a single conversion",
    "MUX": r"AINP\s*=\s*AIN0\s+and\s+AINN\s*=\s*GND",
    "PGA": r"FSR\s*=\s*±\s*2\.048\s*V",
    "MODE": r"Single-shot mode",
    "DR": r"128\s*SPS",
    "COMP_MODE": r"Traditional comparator",
    "COMP_POL": r"Active low",
    "COMP_LAT": r"Nonlatching comparator",
    "COMP_QUE": r"Disable comparator",
}


def matching_rows(pages, pattern):
    return [
        (page, match)
        for page, content in pages
        for match in re.finditer(pattern, content, re.MULTILINE | re.IGNORECASE)
    ]


def draft_spec(text):
    pages = list(enumerate(text.split("\f"), start=1))
    first_page = pages[0][1]
    if not re.search(r"\bSBAS444E\b", first_page) or not re.search(r"\bADS1115\b", first_page):
        raise ValueError("expected a text-based TI ADS1115 datasheet, revision SBAS444E")

    config_tables = []
    for page, content in pages:
        heading = re.search(r"(?m)^\s*Table 8-3\. Config Register Field Descriptions\b", content)
        if heading:
            config_tables.append((page, content[heading.end():]))

    issues = []
    sources = {}

    def extract(key, candidates, section, decode):
        if len(candidates) != 1:
            issues.append(f"{key}: expected one match in {section}, found {len(candidates)}")
            return None
        page, match = candidates[0]
        sources[key] = {"pdf_page": page, "section": section}
        return decode(match)

    spec = {
        "name": "ads1115",
        "datasheet": "https://www.ti.com/lit/ds/symlink/ads1115.pdf",
        "reference": "SBAS444E, sections 8.1.2 and 8.1.3",
        "config_fields": {},
        "sources": sources,
        "review": {"status": "draft", "issues": issues},
    }
    for key, section, label in (
        ("config_register", "8.1.3", "Config"),
        ("result_register", "8.1.2", "Conversion"),
    ):
        pattern = rf"^[ \t]*{re.escape(section)}[ \t]+{label} Register[ \t]+\(P\[1:0\][ \t]*=[ \t]*([01]{{2}})b\)"
        spec[key] = extract(
            key, matching_rows(pages, pattern), section, lambda match: int(match[1], 2)
        )

    table = "Table 8-3"
    for field, description in FIELD_OPTIONS.items():
        key = f"config_fields.{field}"
        layout_pattern = (
            rf"^[ \t]*(\d+)(?::(\d+))?[ \t]+{field}(?:\[\d+:\d+\])?[ \t]+R/W\b"
        )
        layout = extract(
            f"{key}.layout", matching_rows(config_tables, layout_pattern), table,
            lambda match: (int(match[1]), int(match[2] or match[1])),
        )
        # The OS write options can start on the same line as the field name.
        option_pattern = rf"(?<![\w-])([01]+)b[ \t]*:[ \t]*{description}\b"
        value = extract(
            f"{key}.value", matching_rows(config_tables, option_pattern), table,
            lambda match: int(match[1], 2),
        )
        msb, lsb = layout if layout else (None, None)
        width = msb - lsb + 1 if layout else None
        if layout and (not 0 <= lsb <= msb < 16 or value is not None and value >= 1 << width):
            issues.append(f"{key}: bit layout and value are inconsistent")
        spec["config_fields"][field] = {"lsb": lsb, "width": width, "value": value}

    ready = extract(
        "ready_polarity",
        matching_rows(config_tables, r"([01])b[ \t]*:[ \t]*Device is not currently performing a conversion\b"),
        table, lambda match: int(match[1]),
    )
    if ready == 1:
        spec["ready_bit"] = spec["config_fields"]["OS"]["lsb"]
        if "config_fields.OS.layout" in sources:
            sources["ready_bit"] = sources["config_fields.OS.layout"]
    else:
        spec["ready_bit"] = None
        if ready == 0:
            issues.append("ready_bit: generator requires an active-high ready bit")
    return spec


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pdf", type=Path)
    parser.add_argument("output", type=Path, help="new JSON file for manual review")
    args = parser.parse_args()
    try:
        result = subprocess.run(
            ["pdftotext", "-layout", "-enc", "UTF-8", str(args.pdf.resolve()), "-"],
            check=True, capture_output=True, text=True, encoding="utf-8", timeout=30,
        )
        spec = draft_spec(result.stdout)
        with args.output.open("x", encoding="utf-8") as output:
            json.dump(spec, output, indent=2)
            output.write("\n")
    except FileNotFoundError as error:
        if error.filename == "pdftotext":
            parser.exit(1, "drivergen: install pdftotext (poppler-utils)\n")
        parser.exit(1, f"drivergen: {error}\n")
    except subprocess.CalledProcessError as error:
        parser.exit(1, f"drivergen: PDF extraction failed: {error.stderr.strip()}\n")
    except (OSError, ValueError, subprocess.TimeoutExpired) as error:
        parser.exit(1, f"drivergen: {error}\n")

    print(f"Wrote draft {args.output}. Review the values against the cited PDF pages.")
    for issue in spec["review"]["issues"]:
        print(f"Unresolved: {issue}")


if __name__ == "__main__":
    main()

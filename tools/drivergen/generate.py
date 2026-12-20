"""Generate a portable C reader for a reviewed I2C or SPI specification."""

import argparse
import json
import re
from pathlib import Path
from string import Template

from i2c_spec import BURST_FORMAT, FORMAT, integer, render
from spi_spec import FORMAT as SPI_FORMAT, render as render_spi


def substitutions(spec):
    if "review" in spec:
        review = spec["review"]
        if review["status"] != "reviewed" or review["issues"] != []:
            raise ValueError("complete the PDF specification review and resolve its issues before generating")
    name = spec["name"]
    if not isinstance(name, str) or not re.fullmatch(r"[a-z][a-z0-9_]*", name):
        raise ValueError("name must be a lowercase C identifier starting with a letter")
    config = integer(spec["config_register"], 255, "config_register")
    result = integer(spec["result_register"], 255, "result_register")
    if config == result:
        raise ValueError("configuration and result registers must be distinct")
    ready_bit = integer(spec["ready_bit"], 15, "ready_bit")
    bits_used = 0
    config_word = 0
    for field, entry in spec["config_fields"].items():
        lsb = integer(entry["lsb"], 15, f"{field}.lsb")
        width = integer(entry["width"], 16 - lsb, f"{field}.width")
        if width == 0:
            raise ValueError(f"{field}.width must be positive")
        mask = (1 << width) - 1
        value = integer(entry["value"], mask, f"{field}.value")
        if bits_used & (mask << lsb):
            raise ValueError(f"{field} overlaps another field")
        bits_used |= mask << lsb
        config_word |= value << lsb
    if bits_used != 0xFFFF:
        raise ValueError("configuration fields must cover all 16 bits")

    return {
        "name": f"edev_generated_{name}",
        "guard": f"EDEV_GENERATED_{name.upper()}_H",
        "config_reg": f"0x{config:02X}",
        "result_reg": f"0x{result:02X}",
        "config_high": f"0x{config_word >> 8:02X}",
        "config_low": f"0x{config_word & 0xFF:02X}",
        "ready_mask": f"0x{1 << ready_bit:04X}",
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("spec", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    try:
        spec = json.loads(args.spec.read_text(encoding="utf-8"))
        if spec.get("format") in (FORMAT, BURST_FORMAT):
            name, generated = render(spec)
        elif spec.get("format") == SPI_FORMAT:
            name, generated = render_spi(spec)
        elif "format" in spec:
            raise ValueError(f"unsupported format {spec['format']!r}")
        else:
            values = substitutions(spec)
            name = values["name"]
            template_dir = Path(__file__).resolve().parent
            generated = {}
            for extension in ("c", "h"):
                template = (template_dir / f"reader.{extension}.in").read_text(encoding="utf-8")
                generated[extension] = Template(template).substitute(values)
        args.output.mkdir(parents=True, exist_ok=True)
        for extension, output in generated.items():
            (args.output / f"{name}.{extension}").write_text(output, encoding="utf-8")
    except (AttributeError, KeyError, OSError, TypeError, ValueError) as error:
        parser.exit(1, f"drivergen: {error}\n")


if __name__ == "__main__":
    main()

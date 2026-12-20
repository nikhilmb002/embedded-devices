"""Validate and render a reviewed register-based I2C operation."""

import re


FORMAT = "edev-i2c-v1"
BURST_FORMAT = "edev-i2c-v2"
MAX_STEPS = 16
MAX_BURST = 32
C_RESERVED_FIELDS = set("""
auto break case char const continue default do double else enum extern float for goto if int
long register return short signed sizeof static struct switch typedef union unsigned void volatile
while bool true false
""".split())


def validate_name(name, label):
    if not isinstance(name, str) or not re.fullmatch(r"[a-z][a-z0-9_]{0,62}", name):
        raise ValueError(f"{label} must be a lowercase C identifier starting with a letter")


def integer(value, maximum, label, minimum=0):
    if type(value) is not int or not minimum <= value <= maximum:
        raise ValueError(f"{label} must be an integer between {minimum} and {maximum}")
    return value


def validate_fields(obj, fields, label):
    if not isinstance(obj, dict) or obj.keys() != set(fields):
        raise ValueError(f"{label} must contain exactly: {', '.join(fields)}")


def validate_pages(pages, label, allowed_pages=None):
    if not isinstance(pages, list) or not pages:
        raise ValueError(f"{label} must cite at least one PDF page")
    for page in pages:
        integer(page, 100000, f"{label} page", 1)
        if allowed_pages is not None and page not in allowed_pages:
            raise ValueError(f"{label} cites PDF page {page}, outside the supplied pages")
    if len(set(pages)) != len(pages):
        raise ValueError(f"{label} cites the same PDF page more than once")


def validate_spec(spec, allowed_pages=None):
    burst = isinstance(spec, dict) and spec.get("format") == BURST_FORMAT
    fields = ("format", "name", "address", "steps", "notes", "review")
    if not burst:
        fields += ("scale",)
    if isinstance(spec, dict) and "registers" in spec:
        fields += ("registers",)
    validate_fields(spec, fields, "specification")
    if spec["format"] not in (FORMAT, BURST_FORMAT):
        raise ValueError(f"expected format {FORMAT} or {BURST_FORMAT}")
    validate_name(spec["name"], "name")

    address = spec["address"]
    validate_fields(address, ("value", "pages"), "address")
    integer(address["value"], 0x77, "I2C address", 0x08)
    validate_pages(address["pages"], "address", allowed_pages)
    if "registers" in spec:
        validate_registers(spec["registers"], allowed_pages)

    steps = spec["steps"]
    if not isinstance(steps, list) or not 1 <= len(steps) <= MAX_STEPS:
        raise ValueError(f"steps must contain between 1 and {MAX_STEPS} operations")
    for index, step in enumerate(steps[:-1] if burst else steps):
        validate_step(step, index, index == len(steps) - 1, allowed_pages)
    if burst:
        validate_burst(steps[-1], allowed_pages)
    else:
        validate_scale(spec["scale"], allowed_pages)

    if not isinstance(spec["notes"], list):
        raise ValueError("notes must be a list")
    for note in spec["notes"]:
        validate_fields(note, ("text", "pages"), "note")
        if not isinstance(note["text"], str) or not note["text"].strip():
            raise ValueError("note text must be nonempty")
        validate_pages(note["pages"], "note", allowed_pages)

    review = spec["review"]
    validate_fields(review, ("status", "issues"), "review")
    if review["status"] not in ("draft", "reviewed"):
        raise ValueError("review status must be draft or reviewed")
    if not isinstance(review["issues"], list) or any(
        not isinstance(issue, str) or not issue.strip() for issue in review["issues"]
    ):
        raise ValueError("review issues must be a list of nonempty strings")


def validate_scale(scale, allowed_pages):
    validate_fields(scale, ("numerator", "denominator", "unit", "pages"), "scale")
    integer(scale["numerator"], 2**31 - 1, "scale numerator", -(2**31) + 1)
    integer(scale["denominator"], 2**31 - 1, "scale denominator", 1)
    if not isinstance(scale["unit"], str) or not re.fullmatch(r"[A-Za-z0-9%./_-]{1,32}", scale["unit"]):
        raise ValueError("scale unit must be a short ASCII unit such as V, degC or counts")
    validate_pages(scale["pages"], "scale", allowed_pages)


def validate_burst(step, allowed_pages):
    validate_fields(step, ("kind", "register", "width", "fields", "pages"), "final burst")
    if step["kind"] != "burst":
        raise ValueError("use write or poll steps followed by one final burst")
    size = integer(step["width"], MAX_BURST, "burst width", 1)
    integer(step["register"], 256 - size, "burst start register")
    validate_pages(step["pages"], "burst", allowed_pages)
    fields = step["fields"]
    if not isinstance(fields, list) or not 1 <= len(fields) <= MAX_BURST:
        raise ValueError(f"burst must contain between 1 and {MAX_BURST} fields")
    names = set()
    for field in fields:
        validate_fields(field, ("name", "offset", "width", "byte_order", "lsb", "bits", "signed", "pages"),
                        "burst field")
        name = field["name"]
        validate_name(name, "burst field name")
        if name in C_RESERVED_FIELDS:
            raise ValueError(f"burst field {name} is reserved in C")
        if name in names:
            raise ValueError(f"duplicate burst field {name}")
        names.add(name)
        offset = integer(field["offset"], size - 1, f"{name} offset")
        width = integer(field["width"], min(4, size - offset), f"{name} width", 1)
        if field["byte_order"] not in ("big", "little"):
            raise ValueError(f"{name} byte order must be big or little")
        lsb = integer(field["lsb"], width * 8 - 1, f"{name} least significant bit")
        integer(field["bits"], width * 8 - lsb, f"{name} field width", 1)
        if type(field["signed"]) is not bool:
            raise ValueError(f"{name} signed must be a boolean")
        validate_pages(field["pages"], name, allowed_pages)


def validate_registers(registers, allowed_pages):
    if not isinstance(registers, list) or len(registers) > 256:
        raise ValueError("registers must be a list of at most 256 register names")
    used = set()
    for register in registers:
        validate_fields(register, ("address", "name", "pages"), "register name")
        address = integer(register["address"], 255, "register address")
        if address in used:
            raise ValueError(f"register address {address} has more than one name")
        name = register["name"]
        if not isinstance(name, str) or not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9 _./()-]{0,63}", name):
            raise ValueError("register name must be a short label from the datasheet")
        validate_pages(register["pages"], "register name", allowed_pages)
        used.add(address)


def validate_step(step, index, final, allowed_pages):
    label = f"step {index + 1}"
    kind = step.get("kind") if isinstance(step, dict) else None
    if kind not in ("write", "poll", "read") or final != (kind == "read"):
        raise ValueError("use write or poll steps followed by one final read")
    if kind == "write":
        validate_fields(step, ("kind", "bytes", "pages"), label)
        data = step["bytes"]
        if not isinstance(data, list) or not 1 <= len(data) <= 32:
            raise ValueError(f"{label} must write between 1 and 32 bytes")
        for value in data:
            integer(value, 255, f"{label} byte")
    else:
        fields = ("mask", "equals") if kind == "poll" else ("lsb", "bits", "signed")
        validate_fields(step, ("kind", "register", "width", "byte_order", "pages", *fields), label)
        integer(step["register"], 255, f"{label} register")
        width = integer(step["width"], 4, f"{label} byte width", 1)
        if step["byte_order"] not in ("big", "little"):
            raise ValueError(f"{label} byte order must be big or little")
        if kind == "poll":
            mask = integer(step["mask"], (1 << (width * 8)) - 1, f"{label} mask", 1)
            target = integer(step["equals"], mask, f"{label} expected masked value")
            if target & ~mask:
                raise ValueError(f"{label} expected value includes bits outside its mask")
        else:
            lsb = integer(step["lsb"], width * 8 - 1, f"{label} least significant bit")
            integer(step["bits"], width * 8 - lsb, f"{label} field width", 1)
            if type(step["signed"]) is not bool:
                raise ValueError(f"{label} signed must be a boolean")
    validate_pages(step["pages"], label, allowed_pages)


def hex_byte(value):
    return f"0x{value:02X}"


def read_arguments(step):
    big_endian = "true" if step["byte_order"] == "big" else "false"
    return f"dev, {hex_byte(step['register'])}, {step['width']}, {big_endian}, &word"


def render_steps(steps):
    lines = []
    for index, step in enumerate(steps):
        kind = step["kind"]
        if kind == "write":
            bytes_c = ", ".join(map(hex_byte, step["bytes"]))
            lines += [
                f"    const uint8_t write_{index}[] = {{ {bytes_c} }};",
                f"    result = edev_i2c_dev_write(dev, write_{index}, sizeof write_{index});",
                "    if (result != EDEV_OK) return result;",
            ]
        elif kind == "poll":
            lines += [
                "    for (;;) {",
                f"        result = read_word({read_arguments(step)});",
                "        if (result != EDEV_OK) return result;",
                f"        if ((word & 0x{step['mask']:X}u) == 0x{step['equals']:X}u) break;",
                "        if (timeout_ms == 0) return EDEV_ERR_TIMEOUT;",
                "        --timeout_ms;",
                "        edev_delay_ms(1);",
                "    }",
            ]
        else:
            mask = (1 << step["bits"]) - 1
            lines += [
                f"    result = read_word({read_arguments(step)});",
                "    if (result != EDEV_OK) return result;",
                f"    int64_t value = (word >> {step['lsb']}) & 0x{mask:X}u;",
            ]
            if step["signed"]:
                sign = 1 << (step["bits"] - 1)
                lines.append(f"    if (value & {sign}LL) value -= {sign * 2}LL;")
            lines += ["    *raw = value;", "    return EDEV_OK;"]
        if kind != "read":
            lines.append("")
    return "\n".join(lines)


def render_burst(spec, name, macro):
    burst = spec["steps"][-1]
    setup = spec["steps"][:-1]
    fields = burst["fields"]
    members = "\n".join(f"    int64_t {field['name']};" for field in fields)
    signature = f"int {name}_read(edev_i2c_dev_t *dev, uint32_t timeout_ms, {name}_sample_t *sample)"
    header = f"""#ifndef {macro}_H
#define {macro}_H

#include "edev/bus/i2c_dev.h"

#define {macro}_ADDRESS {hex_byte(spec['address']['value'])}

typedef struct {{
{members}
}} {name}_sample_t;

/* Polling spends up to timeout_ms in 1 ms delays. Bus transfers take additional time.
 * The sample is unchanged on failure. */
{signature};

#endif
"""
    assignments = []
    for field in fields:
        order = "true" if field["byte_order"] == "big" else "false"
        mask = (1 << field["bits"]) - 1
        target = f"sample->{field['name']}"
        assignments.append(
            f"    {target} = (assemble(&bytes[{field['offset']}], {field['width']}, {order})"
            f" >> {field['lsb']}) & 0x{mask:X}u;"
        )
        if field["signed"]:
            sign = 1 << (field["bits"] - 1)
            assignments.append(f"    if ({target} & {sign}LL) {target} -= {2 * sign}LL;")
    polling = any(step["kind"] == "poll" for step in setup)
    source = f'#include "{name}.h"\n'
    if polling:
        source += '#include "edev/edev_delay.h"\n'
    source += """
static uint32_t assemble(const uint8_t *bytes, size_t width, bool big_endian)
{
    uint32_t word = 0;
    for (size_t i = 0; i < width; ++i) {
        size_t index = big_endian ? i : width - 1 - i;
        word = (word << 8) | bytes[index];
    }
    return word;
}
"""
    if polling:
        source += """
static int read_word(edev_i2c_dev_t *dev, uint8_t reg, size_t width,
                     bool big_endian, uint32_t *word)
{
    uint8_t bytes[4];
    int result = edev_i2c_dev_read_regs(dev, reg, bytes, width);
    if (result == EDEV_OK) *word = assemble(bytes, width, big_endian);
    return result;
}
"""
    source += f"\n{signature}\n{{\n    if (!dev || !sample) return EDEV_ERR_INVAL;\n"
    source += "    uint32_t word;\n" if polling else "    (void)timeout_ms;\n"
    source += f"""    int result;
{render_steps(setup)}
    uint8_t bytes[{burst['width']}];
    result = edev_i2c_dev_read_regs(dev, {hex_byte(burst['register'])}, bytes, sizeof bytes);
    if (result != EDEV_OK) return result;

{chr(10).join(assignments)}
    return EDEV_OK;
}}
"""
    return name, {"c": source, "h": header}


def render(spec):
    validate_spec(spec)
    if spec["review"] != {"status": "reviewed", "issues": []}:
        raise ValueError("complete the PDF specification review and resolve its issues before generating")

    name = f"edev_generated_{spec['name']}"
    macro = name.upper()
    if spec["format"] == BURST_FORMAT:
        return render_burst(spec, name, macro)
    signature = f"int {name}_read(edev_i2c_dev_t *dev, uint32_t timeout_ms, int64_t *raw)"
    scale_signature = f"double {name}_scale(int64_t raw)"
    scale = spec["scale"]
    polling = any(step["kind"] == "poll" for step in spec["steps"])
    delay_include = '#include "edev/edev_delay.h"\n' if polling else ""
    unused_timeout = "" if polling else "    (void)timeout_ms;\n"
    header = f"""#ifndef {macro}_H
#define {macro}_H

#include "edev/bus/i2c_dev.h"

#define {macro}_ADDRESS {hex_byte(spec['address']['value'])}
#define {macro}_UNIT "{scale['unit']}"

/* Polling spends up to timeout_ms in 1 ms delays. Bus transfers take additional time.
 * On failure, raw is unchanged. */
{signature};
{scale_signature};

#endif
"""
    source = f"""#include "{name}.h"
{delay_include}
static int read_word(edev_i2c_dev_t *dev, uint8_t reg, size_t width,
                     bool big_endian, uint32_t *word)
{{
    uint8_t bytes[4];
    int result = edev_i2c_dev_read_regs(dev, reg, bytes, width);
    if (result != EDEV_OK) return result;

    *word = 0;
    for (size_t i = 0; i < width; ++i) {{
        size_t index = big_endian ? i : width - 1 - i;
        *word = (*word << 8) | bytes[index];
    }}
    return EDEV_OK;
}}

{signature}
{{
    if (!dev || !raw) return EDEV_ERR_INVAL;
{unused_timeout}
    int result;
    uint32_t word;
{render_steps(spec['steps'])}
}}

{scale_signature}
{{
    return (double)raw * {scale['numerator']}.0 / {scale['denominator']}.0;
}}
"""
    return name, {"c": source, "h": header}

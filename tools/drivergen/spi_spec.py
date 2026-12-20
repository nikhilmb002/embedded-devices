"""Validate and generate byte-oriented, single-chip-select SPI reads."""

from i2c_spec import hex_byte, integer, validate_fields, validate_name, validate_pages


FORMAT = "edev-spi-v1"


def validate_spec(spec):
    validate_fields(spec, ("format", "name", "chip_select", "operations", "review"), "SPI specification")
    if spec["format"] != FORMAT:
        raise ValueError(f"expected format {FORMAT}")
    validate_name(spec["name"], "name")
    if spec["chip_select"] != "active-low-per-operation":
        raise ValueError("SPI chip_select must be active-low-per-operation")
    if spec["review"] != {"status": "reviewed", "issues": []}:
        raise ValueError("complete the PDF specification review and resolve its issues before generating")
    operations = spec["operations"]
    if not isinstance(operations, list) or not 1 <= len(operations) <= 32:
        raise ValueError("SPI operations must contain 1 to 32 entries")
    names = set()
    for operation in operations:
        validate_fields(operation, ("name", "opcode", "address", "dummy_cycles", "read_length", "pages"),
                        "SPI operation")
        name = operation["name"]
        validate_name(name, "operation name")
        if name in names:
            raise ValueError(f"duplicate SPI operation {name}")
        names.add(name)
        integer(operation["opcode"], 255, f"{name} opcode")
        dummy = integer(operation["dummy_cycles"], 64, f"{name} dummy cycles")
        if dummy % 8:
            raise ValueError(f"{name} dummy cycles must be a multiple of 8")
        length = operation["read_length"]
        if length is not None:
            integer(length, 65535, f"{name} read length", 1)
        address = operation["address"]
        if address is not None:
            validate_fields(address, ("bytes", "byte_order", "limit"), f"{name} address")
            width = integer(address["bytes"], 4, f"{name} address width", 1)
            if address["byte_order"] not in ("big", "little"):
                raise ValueError(f"{name} address byte order must be big or little")
            integer(address["limit"], 1 << (width * 8), f"{name} exclusive address limit",
                    length if length is not None else 1)
        validate_pages(operation["pages"], name)


def render_operation(driver, operation):
    address = operation["address"]
    length = operation["read_length"]
    params = ["edev_spi_dev_t *dev"]
    checks = []
    if address is not None:
        params.append("uint32_t address")
    params.append("uint8_t *data")
    if length is None:
        params.append("size_t length")
        checks.append("length == 0")
    read_length = "length" if length is None else f"{length}u"
    command = [hex_byte(operation["opcode"])]
    if address is not None:
        limit = f"UINT64_C({address['limit']})"
        if length is None:
            if address["limit"] < 1 << 32:
                checks.append(f"(uint64_t)address >= {limit}")
            checks.append(f"length > {limit} - address")
        elif address["limit"] - length < 0xFFFFFFFF:
            checks.append(f"address > UINT32_C({address['limit'] - length})")
        byte_indices = range(address["bytes"])
        if address["byte_order"] == "big":
            byte_indices = reversed(byte_indices)
        command.extend("(uint8_t)address" if index == 0 else f"(uint8_t)(address >> {index * 8})"
                       for index in byte_indices)
    command.extend(["0xFF"] * (operation["dummy_cycles"] // 8))
    signature = f"int {driver}_{operation['name']}({', '.join(params)})"
    lines = [signature, "{"]
    if checks:
        lines.append(f"    if ({' || '.join(checks)}) return EDEV_ERR_INVAL;")
    lines.extend((f"    const uint8_t header[] = {{ {', '.join(command)} }};",
                  f"    return edev_spi_dev_xfer(dev, header, sizeof header, data, {read_length});",
                  "}"))
    return signature, "\n".join(lines)


def render(spec):
    validate_spec(spec)
    driver = f"edev_generated_{spec['name']}"
    guard = f"{driver.upper()}_H"
    operations = [render_operation(driver, operation) for operation in spec["operations"]]
    declarations = "\n".join(signature + ";" for signature, _ in operations)
    definitions = "\n\n".join(definition for _, definition in operations)
    header = f"""#ifndef {guard}
#define {guard}

#include "edev/bus/spi_dev.h"

/* Command, address, dummy clocks and response share one chip-select assertion.
 * The caller supplies a bus configured for the device and a writable data buffer. */
{declarations}

#endif
"""
    return driver, {"c": f'#include "{driver}.h"\n\n{definitions}\n', "h": header}

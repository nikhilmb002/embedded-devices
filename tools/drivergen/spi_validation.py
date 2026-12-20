"""Build independent SPI transaction fixtures for a generated C reader."""

from pathlib import Path

from i2c_spec import integer, validate_fields


SIMULATORS = {
    "w25q32": (
        "tools/drivergen/test_spi_w25q32.c",
        "src/backends/host_mock/flash_sim.c",
        "src/bus/edev_delay.c",
        "src/drivers/storage/w25q32.c",
    ),
}
FAILURES = {
    None: "SPI_DONE", "assert": "SPI_ASSERT", "write": "SPI_WRITE",
    "read": "SPI_READ", "release": "SPI_RELEASE",
}


def array_bytes(data, label, limit):
    if not isinstance(data, list) or not 1 <= len(data) <= limit:
        raise ValueError(f"{label} must contain 1 to {limit} bytes")
    return ", ".join(str(integer(value, 255, f"{label} byte")) for value in data)


def case_source(case, index, driver, operations):
    keys = ("operation", "cs", "address", "tx", "rx", "failure")
    validate_fields(case, keys, f"SPI fixture case {index}")
    name = case["operation"]
    if not isinstance(name, str) or name not in operations:
        raise ValueError(f"SPI fixture case {index} references an unknown operation")
    operation = operations[name]
    cs = integer(case["cs"], 255, "chip-select line")
    arguments = ["&device"]
    if operation["address"] is not None:
        address = integer(case["address"], 0xFFFFFFFF, "address")
        arguments.append(f"UINT32_C({address})")
    elif case["address"] is not None:
        raise ValueError(f"{name} does not take an address")
    tx = array_bytes(case["tx"], "command header", 13)
    rx = array_bytes(case["rx"], "response", 65535)
    arguments.append("received")
    if operation["read_length"] is None:
        arguments.append("sizeof received")
    elif operation["read_length"] != len(case["rx"]):
        raise ValueError(f"{name} response length does not match the operation")
    failure = case["failure"]
    if failure is not None and (not isinstance(failure, str) or failure not in FAILURES):
        raise ValueError("SPI fixture failure must be null, assert, write, read, or release")
    expected = "EDEV_OK" if failure is None else "EDEV_ERR_IO"
    return f"""
static int case_{index}(void)
{{
    const uint8_t tx[] = {{ {tx} }};
    const uint8_t rx[] = {{ {rx} }};
    uint8_t received[sizeof rx] = {{0}};
    spi_fixture_t fixture = {{
        .cs = {cs}, .tx = tx, .tx_length = sizeof tx, .rx = rx, .rx_length = sizeof rx,
        .failure = {FAILURES[failure]}, .next = SPI_ASSERT,
    }};
    edev_spi_bus_t bus = {{ .ops = &spi_fixture_ops, .ctx = &fixture }};
    edev_spi_dev_t device;
    edev_spi_dev_init(&device, &bus, {cs});
    int result = {driver}_{name}({', '.join(arguments)});
    if (result != {expected} || fixture.mismatch || fixture.next != SPI_DONE ||
        (result == EDEV_OK && memcmp(received, rx, sizeof rx) != 0)) {{
        fprintf(stderr, "SPI case {index} ({name}) failed: status %d, next phase %d\\n",
                result, (int)fixture.next);
        return 1;
    }}
    return 0;
}}
"""


def fixture_plan(spec, driver, fixture):
    keys = ("cases", "simulator") if isinstance(fixture, dict) and "simulator" in fixture else ("cases",)
    validate_fields(fixture, keys, "SPI fixtures")
    cases = fixture["cases"]
    if not isinstance(cases, list) or not 1 <= len(cases) <= 64:
        raise ValueError("SPI fixtures must contain 1 to 64 cases")
    operations = {operation["name"]: operation for operation in spec["operations"]}
    harness = f'#include "{driver}.h"\n#include "spi_fixture.h"\n'
    exercised = set()
    for index, case in enumerate(cases, 1):
        try:
            harness += case_source(case, index, driver, operations)
        except ValueError as error:
            raise ValueError(f"SPI case {index}: {error}") from error
        if case["failure"] is None:
            exercised.add(case["operation"])
    missing = operations.keys() - exercised
    if missing:
        raise ValueError(f"SPI fixtures need a successful case for: {', '.join(sorted(missing))}")
    harness += "\nint main(void)\n{\n"
    harness += "".join(f"    if (case_{index}()) return 1;\n" for index in range(1, len(cases) + 1))
    harness += "    return 0;\n}\n"
    simulator_sources = ()
    if "simulator" in fixture:
        simulator = fixture["simulator"]
        if not isinstance(simulator, str) or simulator != spec["name"] or simulator not in SIMULATORS:
            raise ValueError("SPI fixture simulator must match a supported device")
        simulator_sources = tuple(map(Path, SIMULATORS[simulator]))
    return harness, len(cases), simulator_sources

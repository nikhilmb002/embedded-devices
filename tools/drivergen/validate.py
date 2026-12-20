"""Validate a reviewed I2C or SPI spec by running its generated C against fixtures."""

import argparse
import json
import math
import os
import shlex
import subprocess
import tempfile
from pathlib import Path

from i2c_spec import BURST_FORMAT, integer, render, validate_fields
from spi_spec import FORMAT as SPI_FORMAT, render as render_spi
from spi_validation import fixture_plan as spi_fixture_plan


ROOT = Path(__file__).resolve().parents[2]
RESULTS = {"ok": "EDEV_OK", "nack": "EDEV_ERR_NACK",
           "timeout": "EDEV_ERR_TIMEOUT", "io": "EDEV_ERR_IO"}


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8"))


def transactions_source(transactions):
    if not isinstance(transactions, list) or not 1 <= len(transactions) <= 4096:
        raise ValueError("transactions must contain 1 to 4096 transfers")
    payload, entries = [], []
    for index, transfer in enumerate(transactions, 1):
        label = f"transaction {index}"
        validate_fields(transfer, ("address", "op", "nostop", "result", "bytes", "length"), label)
        address = integer(transfer["address"], 0x7F, f"{label} address")
        length = integer(transfer["length"], 32, f"{label} length", 1)
        op, nostop, result, data = (transfer[key] for key in ("op", "nostop", "result", "bytes"))
        if op not in ("read", "write") or type(nostop) is not bool:
            raise ValueError(f"{label} needs read/write and a boolean nostop")
        if not isinstance(result, str) or result not in RESULTS:
            raise ValueError(f"{label} has an unknown result")
        used = 0 if op == "read" and result != "ok" else length
        if not isinstance(data, list) or len(data) != used:
            raise ValueError(f"{label} requires {used} payload bytes")
        entries.append(f"        {{ {length}, {len(payload)}, {RESULTS[result]}, {address}, "
                       f"{int(op == 'read')}, {int(nostop)} }},")
        payload.extend(integer(value, 255, f"{label} byte") for value in data)
    return entries, payload


def check_fields(spec, name, case):
    expected = case["expected"]
    checks = []
    if spec["format"] == BURST_FORMAT:
        fields = [field["name"] for field in spec["steps"][-1]["fields"]]
        validate_fields(expected, fields, "expected burst fields")
        declaration = f"{name}_sample_t sample = {{0}};"
        for field in fields:
            value = integer(expected[field], 0xFFFFFFFF, field, -(2**31))
            checks.append((field, f"sample.{field}", value))
    else:
        if isinstance(expected, dict):
            validate_fields(expected, ("raw", "scaled"), "expected sample")
            scaled = expected["scaled"]
            if type(scaled) not in (float, int) or not math.isfinite(scaled):
                raise ValueError("expected scaled value must be finite")
            expected = expected["raw"]
        else:
            scaled = None
        declaration = "int64_t sample = 0;"
        checks.append(("raw", "sample", integer(expected, 0xFFFFFFFF, "raw", -(2**31))))
        if scaled is not None:
            scaled_c = repr(float(scaled))
            checks.append(("scaled", f"{name}_scale(sample)", scaled_c))
    code = []
    for field, expression, value in checks:
        if field == "scaled" and isinstance(value, str):
            condition = f"!(fabs({expression} - ({value})) <= 1e-12 * (1 + fabs({value})))"
            code.append(f'    if ({condition}) {{ fprintf(stderr, "scaled value differs: %.17g\\n",'
                        f' {expression}); return 1; }}')
        else:
            code.append(f'    if ({expression} != {value}LL) {{ fprintf(stderr,'
                        f' "{field}: expected {value}, got %" PRId64 "\\n", {expression}); return 1; }}')
    return declaration, code


def case_source(spec, name, index, case):
    failing = isinstance(case, dict) and "expected_error" in case
    expectation = "expected_error" if failing else "expected"
    validate_fields(case, ("timeout_ms", "transactions", expectation), f"case {index}")
    timeout = integer(case["timeout_ms"], 0xFFFFFFFF, "timeout_ms")
    entries, payload = transactions_source(case["transactions"])
    if failing:
        error = case["expected_error"]
        if error not in ("nack", "timeout", "io"):
            raise ValueError("expected_error must be nack, timeout, or io")
        expected_result = RESULTS[error]
        if spec["format"] == BURST_FORMAT:
            type_name = f"{name}_sample_t"
            fields = [field["name"] for field in spec["steps"][-1]["fields"]]
            declaration = f"{type_name} sample = {{" + ", ".join(f".{field} = INT64_MIN" for field in fields) + "};"
            changed = " || ".join(f"sample.{field} != INT64_MIN" for field in fields)
        else:
            declaration = "int64_t sample = INT64_MIN;"
            changed = "sample != INT64_MIN"
        checks = [f'    if ({changed}) {{ fprintf(stderr, "output changed on error\\n"); return 1; }}']
    else:
        expected_result = RESULTS["ok"]
        declaration, checks = check_fields(spec, name, case)
    data = ", ".join(map(str, payload or [0]))
    return f"""
static int case_{index}(void)
{{
    edev_i2c_trace_entry_t entries[] = {{
{chr(10).join(entries)}
    }};
    uint8_t payload[] = {{ {data} }};
    const edev_i2c_trace_t trace = {{
        .entries = entries, .count = {len(entries)}, .capacity = {len(entries)},
        .payload = payload, .payload_size = {len(payload)}, .payload_capacity = sizeof payload,
    }};
    edev_i2c_bus_t bus;
    edev_i2c_replay_t replay;
    if (edev_i2c_replay_init(&bus, &replay, &trace) != EDEV_OK) return 1;
    edev_i2c_dev_t device;
    edev_i2c_dev_init(&device, &bus, {name.upper()}_ADDRESS);
    {declaration}
    int result = {name}_read(&device, {timeout}u, &sample);
    if (result != {expected_result} || !edev_i2c_replay_finished(&replay)) {{
        fprintf(stderr, "result %d at transaction %zu of %zu%s\\n",
                result, replay.next + (replay.next < trace.count), trace.count,
                replay.mismatch ? " (transfer mismatch)" : "");
        return 1;
    }}
{chr(10).join(checks)}
    return 0;
}}
"""


def i2c_fixture_plan(spec, name, fixture):
    validate_fields(fixture, ("cases",), "fixtures")
    cases = fixture["cases"]
    if not isinstance(cases, list) or not 1 <= len(cases) <= 64:
        raise ValueError("fixtures must contain 1 to 64 cases")
    harness = f'#include "{name}.h"\n#include "edev/trace/i2c_trace.h"\n'
    harness += "#include <inttypes.h>\n#include <math.h>\n#include <stdio.h>\n"
    for index, case in enumerate(cases, 1):
        try:
            harness += case_source(spec, name, index, case)
        except ValueError as error:
            raise ValueError(f"case {index}: {error}") from error
    harness += "\nint main(void)\n{\n"
    for index in range(1, len(cases) + 1):
        harness += (f'    if (case_{index}()) {{ fprintf(stderr, "fixture case {index} failed\\n");'
                    ' return 1; }\n')
    harness += "    return 0;\n}\n"
    return harness, len(cases), ()


def compile_and_run(compiler, work, label, sources):
    executable = work / label
    try:
        includes = (ROOT / "include", ROOT / "tests", ROOT / "tools/drivergen", work)
        subprocess.run([*compiler, "-std=c99", "-Wall", "-Wextra", "-Werror",
                        *(f"-I{path}" for path in includes), *map(str, sources),
                        "-o", str(executable), "-lm"], check=True)
    except (OSError, subprocess.SubprocessError) as error:
        raise ValueError(f"{label} compile: {error}") from error
    try:
        subprocess.run([str(executable)], check=True, timeout=30)
    except (OSError, subprocess.SubprocessError) as error:
        raise ValueError(f"{label} execution: {error}") from error


def validate(spec_path, fixtures_path, compiler, output_dir=None):
    stage = "schema/generation"
    try:
        spec = read_json(spec_path)
        spi = isinstance(spec, dict) and spec.get("format") == SPI_FORMAT
        render_driver = render_spi if spi else render
        fixture_plan = spi_fixture_plan if spi else i2c_fixture_plan
        name, output = render_driver(spec)
        stage = "fixtures"
        harness, count, simulator = fixture_plan(spec, name, read_json(fixtures_path))
        library = ["src/bus/spi_dev.c"] if spi else [
            "src/bus/i2c_dev.c", "src/bus/edev_delay.c", "src/trace/i2c_trace.c",
        ]
        stage = "host validation"
        with tempfile.TemporaryDirectory(prefix="edev-validate-") as directory:
            work = Path(directory)
            for extension, content in output.items():
                (work / f"{name}.{extension}").write_text(content, encoding="utf-8")
            (work / "fixture.c").write_text(harness, encoding="utf-8")
            sources = [work / f"{name}.c", *(ROOT / path for path in library)]
            compile_and_run(compiler, work, "fixture", [work / "fixture.c", *sources])
            if simulator:
                compile_and_run(compiler, work, "simulator", [*sources, *(ROOT / path for path in simulator)])
        if output_dir is not None:
            stage = "save generated files"
            output_dir.mkdir(parents=True, exist_ok=True)
            for extension, content in output.items():
                (output_dir / f"{name}.{extension}").write_text(content, encoding="utf-8")
    except (OSError, ValueError) as error:
        raise ValueError(f"{stage}: {error}") from error
    extra = " and simulator comparison" if simulator else ""
    print(f"{spec['name']}: validated, generated, compiled and passed {count} fixture case(s){extra}")
    if output_dir is not None:
        print(f"Generated C and header saved to {output_dir}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("spec", type=Path)
    parser.add_argument("--fixtures", type=Path,
                        help="independent JSON fixtures (default: fixtures/<spec-stem>.json)")
    parser.add_argument("--cc", default=os.environ.get("CC", "cc"), help="host C compiler")
    parser.add_argument("--output", type=Path, help="save the generated C and header after validation")
    args = parser.parse_args()
    fixtures = args.fixtures or args.spec.parent.parent / "fixtures" / args.spec.name
    try:
        compiler = shlex.split(args.cc)
        if not compiler:
            raise ValueError("host compiler command is empty")
        validate(args.spec, fixtures, compiler, args.output)
    except ValueError as error:
        parser.exit(1, f"drivergen validate: {error}\n")


if __name__ == "__main__":
    main()

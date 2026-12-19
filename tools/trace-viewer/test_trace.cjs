"use strict";

const assert = require("node:assert/strict");
const { execFileSync } = require("node:child_process");
const { mkdtempSync, readFileSync, rmSync, writeFileSync } = require("node:fs");
const { tmpdir } = require("node:os");
const path = require("node:path");
const { test } = require("node:test");
const trace = require("./trace.js");

const data = Uint8Array.from([
    0x45, 0x49, 0x32, 0x31, 3, 0, 0, 0,
    2, 0x48, 0, 0, 0, 0, 1, 0, 0, 0, 1,
    1, 0x48, 0, 0, 0, 0, 2, 0, 0, 0, 0x12, 0x34,
    1, 0x48, 0xFE, 0xFF, 0xFF, 0xFF, 2, 0, 0, 0,
]);

test("decodes repeated starts, read bytes, and signed errors", () => {
    const [write, read, failed] = trace.parseTrace(data);
    assert.equal(write.nostop, true);
    assert.equal(write.address, 0x48);
    assert.equal(write.read, false);
    assert.deepEqual(Array.from(read.payload), [0x12, 0x34]);
    assert.equal(failed.result, -2);
    assert.equal(failed.length, 2);
    assert.equal(failed.payload.length, 0);
});

test("rejects malformed files instead of reading data outside the buffer", () => {
    assert.throws(() => trace.parseTrace(data.subarray(0, 7)), /EI21/);
    assert.throws(() => trace.parseTrace(data.subarray(0, -1)), /incomplete header/);
    const version = data.slice();
    version[3] = 0x32;
    assert.throws(() => trace.parseTrace(version), /EI21/);
    const reserved = data.slice();
    reserved[8] = 4;
    assert.throws(() => trace.parseTrace(reserved), /unknown flags/);
    const unranged = data.slice();
    unranged[14] = 0xFF;
    assert.throws(() => trace.parseTrace(unranged), /incomplete payload/);
    const empty = data.slice();
    empty[14] = 0;
    assert.throws(() => trace.parseTrace(empty), /zero length/);
    const extra = Buffer.concat([data, Uint8Array.of(0)]);
    assert.throws(() => trace.parseTrace(extra), /trailing data/);
    const count = data.slice();
    count[4] = 10;
    assert.throws(() => trace.parseTrace(count), /declared transactions/);
});

test("reports the first difference, including added transfers and failed reads", () => {
    const actual = trace.parseTrace(data);
    assert.equal(trace.firstDifference(actual, actual), null);
    const changed = data.slice();
    changed[30] = 0x35;
    assert.deepEqual(trace.firstDifference(actual, trace.parseTrace(changed)), {
        index: 1, byte: 1, field: "payload", reference: 0x34, comparison: 0x35,
    });
    assert.deepEqual(trace.firstDifference(actual, actual.slice(0, 2)), {
        index: 2, field: "transaction", reference: actual[2], comparison: undefined,
    });
    const timeout = actual.slice();
    timeout[2] = { ...actual[2], result: -1 };
    assert.deepEqual(trace.firstDifference(actual, timeout), {
        index: 2, field: "result", reference: -2, comparison: -1,
    });
});

test("injects a failed read, omits its payload, and can end at the fault", () => {
    const original = data.slice();
    const scenario = trace.injectFault(data, 1, -2);
    const entries = trace.parseTrace(scenario);
    assert.equal(entries.length, 2);
    assert.equal(entries[1].result, -2);
    assert.equal(entries[1].length, 2);
    assert.equal(entries[1].payload.length, 0);
    assert.deepEqual(trace.firstDifference(trace.parseTrace(data), entries), {
        index: 1, field: "result", reference: 0, comparison: -2,
    });
    assert.deepEqual(data, original);
});

test("retains later transfers when selected and preserves a failed write's payload", () => {
    const original = trace.parseTrace(data);
    const read = trace.parseTrace(trace.injectFault(data, 1, -4, true));
    assert.equal(read.length, 3);
    assert.equal(read[1].result, -4);
    assert.deepEqual(read[2], original[2]);
    const write = trace.parseTrace(trace.injectFault(data, 0, -1, true));
    assert.equal(write[0].result, -1);
    assert.deepEqual(write[0].payload, original[0].payload);
    assert.deepEqual(write.slice(1), original.slice(1));
});

test("fault injection rejects unsupported results, out-of-range indices, and failed targets", () => {
    assert.throws(() => trace.injectFault(data, 0, 0), /Choose NACK/);
    assert.throws(() => trace.injectFault(data, 3, -1), /Choose a transaction/);
    assert.throws(() => trace.injectFault(data, NaN, -1), /Choose a transaction/);
    assert.throws(() => trace.injectFault(data, 2, -1), /successful reference/);
});

test("labels only reviewed registers at the expected bus address", () => {
    const ads = JSON.parse(readFileSync(path.join(__dirname, "../drivergen/specs/ads1115.json"), "utf-8"));
    const entries = trace.parseTrace(data);
    const map = trace.readRegisterMap(ads);
    assert.equal(trace.registerAt(entries, 0, map).name, "Config");
    assert.equal(trace.registerAt(entries, 1, map).name, "Config");
    assert.deepEqual(trace.registerAt(entries, 1, map).pages, [25]);
    assert.equal(trace.registerAt(entries, 2, map), undefined);
    assert.equal(trace.registerAt(entries, 1, { ...map, address: 0x49 }), undefined);
    const stopped = [{ ...entries[0], nostop: false }, entries[1]];
    assert.equal(trace.registerAt(stopped, 1, map), undefined);
    const failedPointer = [{ ...entries[0], result: -1 }, entries[1]];
    assert.equal(trace.registerAt(failedPointer, 1, map), undefined);
    assert.throws(() => trace.readRegisterMap({ ...ads, review: { status: "draft", issues: [] } }), /reviewed/);
    assert.throws(() => trace.readRegisterMap({ ...ads, registers: [...ads.registers, ads.registers[0]] }), /duplicate/);
});

test("exports only numeric bytes in a safely named C fixture", () => {
    const fixture = trace.makeFixture(data, "99 My capture!\n.ei2");
    assert.equal(fixture.filename, "edev_99_my_capture_trace.h");
    assert.match(fixture.text, /static const uint8_t edev_99_my_capture_trace\[\]/);
    const bytes = Array.from(fixture.text.matchAll(/0x([0-9A-F]{2})/g), ([, value]) => parseInt(value, 16));
    assert.deepEqual(bytes, Array.from(data));
});

const realCapture = process.env.EDEV_TRACE_CAPTURE;
test("a fixture produced from the C demo decodes with the C replay library", { skip: !realCapture }, () => {
    const dir = mkdtempSync(path.join(tmpdir(), "edev-fixture-"));
    try {
        const root = path.resolve(__dirname, "../..");
        const bytes = readFileSync(realCapture);
        assert.equal(trace.parseTrace(bytes).length, 7);
        const fixture = trace.makeFixture(bytes, "ads1115.ei2");
        writeFileSync(path.join(dir, fixture.filename), fixture.text);
        const testC = path.join(dir, "verify.c");
        writeFileSync(testC, `#include "edev_ads1115_trace.h"
#include "edev/trace/i2c_trace.h"

int main(void)
{
    edev_i2c_trace_entry_t entries[7];
    uint8_t payload[16];
    edev_i2c_trace_t trace;
    if (edev_i2c_trace_init(&trace, entries, 7, payload, sizeof payload) != EDEV_OK)
        return 1;
    if (edev_i2c_trace_decode(&trace, edev_ads1115_trace, sizeof edev_ads1115_trace) != EDEV_OK)
        return 2;
    return trace.count == 7 && payload[trace.payload_size - 1] == 0x90 ? 0 : 3;
}
`);
        const executable = path.join(dir, "verify");
        execFileSync("cc", ["-std=c99", "-Wall", "-Wextra", "-Werror", "-I", path.join(root, "include"),
            testC, path.join(root, "src/trace/i2c_trace.c"), "-o", executable]);
        execFileSync(executable);
    } finally {
        rmSync(dir, { recursive: true, force: true });
    }
});

const demo = process.env.EDEV_TRACE_DEMO;
test("the ADS1115 replay demo returns the injected errors and rejects a replay mismatch", { skip: !realCapture || !demo }, () => {
    const dir = mkdtempSync(path.join(tmpdir(), "edev-fault-"));
    try {
        const bytes = readFileSync(realCapture);
        const scenario = path.join(dir, "fault.ei2");
        const cases = [
            [4, -2, "timeout"],  // Status read after the conversion starts.
            [2, -1, "nack"],     // Write to start the conversion.
            [0, -4, "io"],      // Register pointer write during initialization.
        ];
        for (const [index, result, name] of cases) {
            writeFileSync(scenario, trace.injectFault(bytes, index, result));
            assert.match(execFileSync(demo, ["replay", scenario, name], { encoding: "utf-8" }),
                new RegExp(`ADS1115 returned expected ${name}`));
        }
        const wrongPointer = trace.injectFault(bytes, 0, -4);
        wrongPointer[18] ^= 1;
        writeFileSync(scenario, wrongPointer);
        assert.throws(() => execFileSync(demo, ["replay", scenario, "io"], { stdio: "pipe" }),
            error => error.status === 1 && error.stderr.includes("mismatch"));

        writeFileSync(scenario, trace.injectFault(bytes, 4, -2, true));
        assert.throws(() => execFileSync(demo, ["replay", scenario, "timeout"], { stdio: "pipe" }),
            error => error.status === 1 && error.stderr.includes("Replay stopped"));
    } finally {
        rmSync(dir, { recursive: true, force: true });
    }
});

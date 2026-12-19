"use strict";

const I2cTrace = (() => {
    const MAX_BYTES = 4 * 1024 * 1024;
    const FILE_HEADER = 8;
    const ENTRY_HEADER = 10;
    const MAGIC = [0x45, 0x49, 0x32, 0x31];
    const results = new Map([
        [0, "OK"], [-1, "NACK"], [-2, "Timeout"], [-3, "Invalid"],
        [-4, "I/O error"], [-5, "Unsupported"], [-6, "No space"],
    ]);
    const hex = value => value.toString(16).toUpperCase().padStart(2, "0");
    const addressText = value => `0x${hex(value)}`;
    const resultText = value => results.has(value)
        ? (value === 0 ? "OK" : `${results.get(value)} (${value})`)
        : String(value);

    function parseTrace(bytes) {
        if (bytes.length > MAX_BYTES) throw new Error("This viewer accepts trace files up to 4 MiB.");
        if (bytes.length < FILE_HEADER || MAGIC.some((byte, index) => bytes[index] !== byte)) {
            throw new Error("Expected an EI21 I²C trace file.");
        }

        const data = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
        const count = data.getUint32(4, true);
        if (count > Math.floor((bytes.length - FILE_HEADER) / ENTRY_HEADER)) {
            throw new Error("The trace ends before all declared transactions.");
        }

        const entries = [];
        let offset = FILE_HEADER;
        for (let index = 0; index < count; ++index) {
            const prefix = `Transaction ${index + 1}`;
            if (bytes.length - offset < ENTRY_HEADER) throw new Error(`${prefix} has an incomplete header.`);
            const flags = data.getUint8(offset);
            if (flags > 3) throw new Error(`${prefix} has unknown flags.`);

            const read = (flags & 1) !== 0;
            const nostop = (flags & 2) !== 0;
            const address = data.getUint8(offset + 1);
            const result = data.getInt32(offset + 2, true);
            const length = data.getUint32(offset + 6, true);
            if (length === 0) throw new Error(`${prefix} has zero length.`);

            offset += ENTRY_HEADER;
            const size = read && result !== 0 ? 0 : length;
            if (size > bytes.length - offset) throw new Error(`${prefix} has an incomplete payload.`);
            entries.push({ read, nostop, address, result, length, payload: bytes.subarray(offset, offset + size) });
            offset += size;
        }

        if (offset !== bytes.length) throw new Error("The trace contains trailing data.");
        return entries;
    }

    function firstDifference(reference, comparison) {
        const common = Math.min(reference.length, comparison.length);
        const fields = ["address", "read", "nostop", "length", "result"];
        for (let index = 0; index < common; ++index) {
            const left = reference[index];
            const right = comparison[index];
            const field = fields.find(key => left[key] !== right[key]);
            if (field) return { index, field, reference: left[field], comparison: right[field] };

            const byte = left.payload.findIndex((value, offset) => value !== right.payload[offset]);
            if (byte !== -1) {
                return { index, byte, field: "payload", reference: left.payload[byte], comparison: right.payload[byte] };
            }
        }
        if (reference.length !== comparison.length) {
            return { index: common, field: "transaction", reference: reference[common], comparison: comparison[common] };
        }
        return null;
    }

    function injectFault(bytes, index, result, keepRemaining = false) {
        if (result !== -1 && result !== -2 && result !== -4) {
            throw new Error("Choose NACK, Timeout, or I/O error.");
        }
        const entries = parseTrace(bytes);
        if (!Number.isInteger(index) || index < 0 || index >= entries.length) {
            throw new Error("Choose a transaction from the reference trace.");
        }
        const entry = entries[index];
        if (entry.result !== 0) throw new Error("Choose a successful reference transaction.");

        let start = FILE_HEADER;
        for (let i = 0; i < index; ++i) start += ENTRY_HEADER + entries[i].payload.length;
        const payloadStart = start + ENTRY_HEADER;
        const end = keepRemaining ? bytes.length : payloadStart + entry.payload.length;
        const omitted = entry.read ? entry.payload.length : 0;
        const scenario = new Uint8Array(end - omitted);
        scenario.set(bytes.subarray(0, payloadStart));
        scenario.set(bytes.subarray(payloadStart + omitted, end), payloadStart);

        const header = new DataView(scenario.buffer);
        header.setUint32(4, keepRemaining ? entries.length : index + 1, true);
        header.setInt32(start + 2, result, true);
        return scenario;
    }

    function readRegisterMap(spec) {
        if (spec?.format !== "edev-i2c-v1" || spec.review?.status !== "reviewed"
            || !Array.isArray(spec.review.issues) || spec.review.issues.length !== 0) {
            throw new Error("Select a reviewed edev-i2c-v1 specification with no unresolved issues.");
        }
        const address = spec.address?.value;
        if (!Number.isInteger(address) || address < 8 || address > 0x77 ||
            typeof spec.name !== "string" || !/^[a-z][a-z0-9_]{0,62}$/.test(spec.name)) {
            throw new Error("The specification has an invalid device name or I²C address.");
        }
        if (!Array.isArray(spec.registers) || spec.registers.length === 0 || spec.registers.length > 256) {
            throw new Error("Add reviewed register names and page citations to the specification.");
        }
        const registers = new Map();
        for (const register of spec.registers) {
            if (!Number.isInteger(register?.address) || register.address < 0 || register.address > 255 ||
                registers.has(register.address) || typeof register.name !== "string" ||
                !/^[A-Za-z0-9][A-Za-z0-9 _./()-]{0,63}$/.test(register.name) ||
                !Array.isArray(register.pages) || register.pages.length === 0 ||
                register.pages.some(page => !Number.isInteger(page) || page < 1 || page > 100000) ||
                new Set(register.pages).size !== register.pages.length) {
                throw new Error("The specification contains an invalid or duplicate register name.");
            }
            registers.set(register.address, register);
        }
        return { name: spec.name, address, registers };
    }

    function registerAt(entries, index, map) {
        const entry = entries[index];
        if (!entry || !map || entry.address !== map.address) return undefined;

        if (!entry.read) return map.registers.get(entry.payload[0]);

        const pointer = entries[index - 1];
        if (pointer && !pointer.read && pointer.nostop && pointer.address === entry.address
            && pointer.result === 0 && pointer.length === 1) {
            return map.registers.get(pointer.payload[0]);
        }
        return undefined;
    }

    function fixtureIdentifier(filename) {
        const base = filename.replace(/\.ei2$/i, "").toLowerCase()
            .replace(/[^a-z0-9]+/g, "_").replace(/^_+|_+$/g, "").slice(0, 48);
        return `edev_${base || "capture"}_trace`;
    }

    function makeFixture(bytes, filename) {
        const name = fixtureIdentifier(filename);
        const guard = `${name.toUpperCase()}_H`;
        const lines = [];
        for (let offset = 0; offset < bytes.length; offset += 12) {
            const row = Array.from(bytes.subarray(offset, offset + 12), addressText);
            lines.push(`    ${row.join(", ")},`);
        }
        return {
            filename: `${name}.h`,
            text: `#ifndef ${guard}\n#define ${guard}\n\n#include <stdint.h>\n\n`
                + `static const uint8_t ${name}[] = {\n${lines.join("\n")}\n};\n\n#endif\n`,
        };
    }

    return {
        MAX_BYTES, parseTrace, firstDifference, injectFault, readRegisterMap,
        registerAt, makeFixture, hex, addressText, resultText,
    };
})();

if (typeof module !== "undefined" && module.exports) module.exports = I2cTrace;

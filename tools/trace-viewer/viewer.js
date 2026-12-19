"use strict";

const pageSize = 100;
const byId = id => document.getElementById(id);
const captureViews = ["reference", "comparison", "scenario"];
const state = {
    captures: { reference: null, comparison: null, scenario: null },
    request: { reference: 0, comparison: 0, register: 0 },
    active: "reference",
    compareAgainst: "comparison",
    page: 0,
    registerMap: null,
    difference: null,
    fault: null,
};

function notify(message = "") {
    const notice = byId("notice");
    notice.textContent = message;
    notice.hidden = !message;
}

function capture(bytes, name) {
    const entries = I2cTrace.parseTrace(bytes);
    let reads = 0;
    let errors = 0;
    for (const entry of entries) {
        if (entry.read) ++reads;
        if (entry.result !== 0) ++errors;
    }
    return { bytes, name, entries, reads, errors };
}

function refreshComparison() {
    const { reference, comparison, scenario } = state.captures;
    if (!state.captures[state.compareAgainst]) {
        state.compareAgainst = scenario && !comparison ? "scenario" : "comparison";
    }
    const target = state.captures[state.compareAgainst];
    state.difference = reference && target
        ? I2cTrace.firstDifference(reference.entries, target.entries)
        : null;
}

function formatDifference(field, value) {
    if (field === "address" || field === "payload") return I2cTrace.addressText(value);
    if (field === "read") return value ? "Read" : "Write";
    if (field === "nostop") return value ? "No STOP" : "STOP";
    if (field === "result") return I2cTrace.resultText(value);
    if (field === "transaction") {
        return value
            ? `${value.read ? "Read" : "Write"} · ${I2cTrace.addressText(value.address)} · ${value.length} bytes`
            : "No transaction";
    }
    return `${value} bytes`;
}

function renderComparison() {
    const { reference } = state.captures;
    const target = state.captures[state.compareAgainst];
    const panel = byId("difference");
    panel.hidden = !reference || !target;
    if (panel.hidden) return;

    const mismatch = state.difference;
    panel.classList.toggle("mismatch", Boolean(mismatch));
    byId("difference-values").hidden = !mismatch;
    byId("jump-difference").hidden = !mismatch;
    if (!mismatch) {
        byId("difference-title").textContent = "Traces match";
        byId("difference-detail").textContent = `${reference.entries.length} identical transactions.`;
        return;
    }

    const labels = {
        address: "I²C address", read: "Transfer direction", nostop: "STOP flag",
        length: "Requested length", result: "Transfer result", transaction: "Capture length",
    };
    byId("difference-title").textContent = `First difference at transaction ${mismatch.index + 1}`;
    byId("difference-detail").textContent = mismatch.field === "payload"
        ? `Payload byte ${mismatch.byte + 1}` : labels[mismatch.field];
    byId("diff-reference").textContent = formatDifference(mismatch.field, mismatch.reference);
    byId("comparison-label").textContent = state.compareAgainst === "scenario" ? "Fault scenario" : "Comparison";
    byId("diff-comparison").textContent = formatDifference(mismatch.field, mismatch.comparison);
}

function renderFaultEditor() {
    const reference = state.captures.reference;
    const input = byId("fault-transaction");
    byId("fault-editor").hidden = !reference?.entries.length;
    input.max = reference?.entries.length ?? 1;
    byId("fault-clear").hidden = !state.fault;
    const status = byId("fault-status");
    status.hidden = !state.fault;
    if (state.fault) {
        const { index, result, kept } = state.fault;
        status.textContent = `Transaction ${index + 1} returns ${I2cTrace.resultText(result)}. `
            + (kept ? "Later transactions are included." : "The scenario ends at that transaction.");
    }
}

function appendCell(row, text, className) {
    const cell = document.createElement("td");
    cell.textContent = text;
    if (className) cell.className = className;
    row.append(cell);
    return cell;
}

function renderRows(entries, from, to) {
    const rows = document.createDocumentFragment();
    for (let index = from; index < to; ++index) {
        const entry = entries[index];
        const row = document.createElement("tr");
        row.id = `transaction-${index + 1}`;
        if (state.difference?.index === index) {
            row.classList.add("different-row");
            row.tabIndex = -1;
            row.setAttribute("aria-label", `Transaction ${index + 1}, first difference`);
        }
        const number = appendCell(row, index + 1, "mono row-num");
        if (state.active === "reference" && entry.result === 0) {
            const button = document.createElement("button");
            button.type = "button";
            button.className = "row-fault";
            button.textContent = index + 1;
            button.title = "Simulate a fault here";
            button.setAttribute("aria-label", `Simulate a fault at transaction ${index + 1}`);
            button.addEventListener("click", () => {
                byId("fault-editor").open = true;
                byId("fault-transaction").value = index + 1;
                byId("fault-result").focus();
            });
            number.replaceChildren(button);
        }
        appendCell(row, entry.read ? "Read" : "Write", entry.read ? "read" : "write");
        appendCell(row, I2cTrace.addressText(entry.address), "mono");
        const register = I2cTrace.registerAt(entries, index, state.registerMap);
        const registerCell = appendCell(row, register?.name ?? "—");
        if (register) {
            registerCell.className = "register";
            registerCell.title = `Register ${I2cTrace.addressText(register.address)} · PDF ${register.pages.length === 1 ? "page" : "pages"} ${register.pages.join(", ")}`;
        }
        appendCell(row, entry.nostop ? "No STOP" : "STOP", "bus-end");
        appendCell(row, entry.length, "mono");
        appendCell(row, I2cTrace.resultText(entry.result), entry.result === 0 ? "ok" : "error");
        const preview = Array.from(entry.payload.subarray(0, 24), I2cTrace.hex).join(" ");
        const extra = entry.payload.length > 24 ? ` +${entry.payload.length - 24} bytes` : "";
        appendCell(row, preview ? preview + extra : "—", "mono payload");
        rows.append(row);
    }
    byId("trace-rows").replaceChildren(rows);
}

function renderTable() {
    const selected = state.captures[state.active];
    const count = selected?.entries.length ?? 0;
    const from = state.page * pageSize;
    const to = Math.min(count, from + pageSize);
    byId("view-actions").hidden = !selected;
    byId("table-wrap").hidden = count === 0;
    byId("page-controls").hidden = count <= pageSize;
    byId("export-scenario").hidden = state.active !== "scenario" || !selected;
    for (const key of captureViews) {
        const button = byId(`show-${key}`);
        button.disabled = !state.captures[key];
        if (key === "scenario") button.hidden = !state.captures[key];
        button.setAttribute("aria-pressed", state.active === key);
    }
    byId("trace-summary").textContent = selected
        ? `${selected.name} · ${count} transactions · ${selected.reads} reads · ${count - selected.reads} writes · ${selected.errors} errors`
        : "Load a capture or open the ADS1115 example.";
    byId("page-status").textContent = count ? `${from + 1}–${to} of ${count}` : "";
    byId("previous-page").disabled = state.page === 0;
    byId("next-page").disabled = to >= count;
    renderRows(selected?.entries ?? [], from, to);
}

function render() {
    for (const key of ["reference", "comparison"]) {
        const item = state.captures[key];
        byId(`${key}-file`).textContent = item?.name
            ?? (key === "reference" ? "Choose an EI21 capture" : "Optional second capture");
        byId(`${key}-clear`).hidden = !item;
    }
    byId("register-file").textContent = state.registerMap
        ? `${state.registerMap.name} · ${I2cTrace.addressText(state.registerMap.address)}`
        : "Optional edev-i2c-v1 JSON";
    byId("register-clear").hidden = !state.registerMap;
    renderFaultEditor();
    renderComparison();
    renderTable();
}

function setCapture(key, next, page = 0) {
    if (key === "reference") {
        state.captures.scenario = null;
        state.fault = null;
        byId("fault-transaction").value = "";
    }
    state.captures[key] = next;
    if (next && key !== "reference") state.compareAgainst = key;
    if (next || !state.captures[state.active]) {
        state.active = next ? key : (captureViews.find(view => state.captures[view]) ?? "reference");
    }
    state.page = page;
    refreshComparison();
    render();
}

function watchInput(key, maxBytes, readFile) {
    const input = byId(`${key}-input`);
    input.addEventListener("change", async () => {
        const file = input.files[0];
        if (!file) return;
        input.value = "";
        const request = ++state.request[key];
        try {
            if (file.size > maxBytes) throw new Error("The selected file is too large for this viewer.");
            const next = await readFile(file);
            if (request !== state.request[key]) return;
            notify();
            if (key === "register") {
                state.registerMap = next;
                render();
            } else {
                setCapture(key, next);
            }
        } catch (error) {
            if (request === state.request[key]) notify(`${file.name}: ${error.message}`);
        }
    });

    byId(`${key}-clear`).addEventListener("click", () => {
        ++state.request[key];
        notify();
        if (key === "register") {
            state.registerMap = null;
            render();
        } else {
            setCapture(key, null);
        }
        input.focus();
    });
}

for (const key of ["reference", "comparison"]) {
    watchInput(key, I2cTrace.MAX_BYTES, async file => capture(new Uint8Array(await file.arrayBuffer()), file.name));
}
for (const key of captureViews) {
    byId(`show-${key}`).addEventListener("click", () => {
        state.active = key;
        if (key !== "reference") state.compareAgainst = key;
        state.page = 0;
        refreshComparison();
        renderComparison();
        renderTable();
    });
}
watchInput("register", 256 * 1024, async file => I2cTrace.readRegisterMap(JSON.parse(await file.text())));

byId("previous-page").addEventListener("click", () => {
    --state.page;
    renderTable();
});
byId("next-page").addEventListener("click", () => {
    ++state.page;
    renderTable();
});
byId("jump-difference").addEventListener("click", () => {
    const index = state.difference.index;
    if (state.active !== "reference" && state.active !== state.compareAgainst) {
        state.active = state.compareAgainst;
    }
    if (state.captures[state.active].entries.length <= index) {
        state.active = state.active === "reference" ? state.compareAgainst : "reference";
    }
    state.page = Math.floor(index / pageSize);
    renderTable();
    byId(`transaction-${index + 1}`).focus();
});

function download(content, filename, type) {
    const url = URL.createObjectURL(new Blob([content], { type }));
    const link = document.createElement("a");
    link.href = url;
    link.download = filename;
    link.click();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
}

byId("export-fixture").addEventListener("click", () => {
    const selected = state.captures[state.active];
    const fixture = I2cTrace.makeFixture(selected.bytes, selected.name);
    download(fixture.text, fixture.filename, "text/plain");
});

byId("export-scenario").addEventListener("click", () => {
    const scenario = state.captures.scenario;
    download(scenario.bytes, scenario.name, "application/octet-stream");
});

byId("fault-form").addEventListener("submit", event => {
    event.preventDefault();
    const reference = state.captures.reference;
    if (!reference) return;
    const index = byId("fault-transaction").valueAsNumber - 1;
    const result = Number(byId("fault-result").value);
    const kept = byId("fault-suffix").value === "keep";
    try {
        const bytes = I2cTrace.injectFault(reference.bytes, index, result, kept);
        const base = reference.name.replace(/\.ei2$/i, "").replace(/[^a-zA-Z0-9-]+/g, "-").slice(0, 24);
        const faultName = { "-1": "nack", "-2": "timeout", "-4": "io" }[result];
        const scenario = capture(bytes, `${base || "capture"}-t${index + 1}-${faultName}.ei2`);
        state.fault = { index, result, kept };
        notify();
        setCapture("scenario", scenario, Math.floor(index / pageSize));
    } catch (error) {
        notify(error.message);
    }
});

byId("fault-clear").addEventListener("click", () => {
    state.fault = null;
    notify();
    setCapture("scenario", null);
    byId("fault-transaction").focus();
});

byId("load-demo").addEventListener("click", () => {
    // The host ADS1115 example records these seven transfers.
    const bytes = Uint8Array.from([
        0x45, 0x49, 0x32, 0x31, 7, 0, 0, 0,
        2, 0x48, 0, 0, 0, 0, 1, 0, 0, 0, 1,
        1, 0x48, 0, 0, 0, 0, 2, 0, 0, 0, 0x80, 0,
        0, 0x48, 0, 0, 0, 0, 3, 0, 0, 0, 1, 0xC5, 0x83,
        2, 0x48, 0, 0, 0, 0, 1, 0, 0, 0, 1,
        1, 0x48, 0, 0, 0, 0, 2, 0, 0, 0, 0xC5, 0x83,
        2, 0x48, 0, 0, 0, 0, 1, 0, 0, 0, 0,
        1, 0x48, 0, 0, 0, 0, 2, 0, 0, 0, 0x65, 0x90,
    ]);
    const changed = bytes.slice();
    changed[changed.length - 1] = 0x94;
    for (const key of Object.keys(state.request)) ++state.request[key];
    state.captures.reference = capture(bytes, "ads1115-reference.ei2");
    state.captures.comparison = capture(changed, "ads1115-comparison.ei2");
    state.captures.scenario = null;
    state.fault = null;
    state.compareAgainst = "comparison";
    byId("fault-transaction").value = "";
    state.registerMap = I2cTrace.readRegisterMap({
        format: "edev-i2c-v1", name: "ads1115", address: { value: 0x48 },
        review: { status: "reviewed", issues: [] },
        registers: [
            { address: 0, name: "Conversion", pages: [24] },
            { address: 1, name: "Config", pages: [25] },
        ],
    });
    state.active = "reference";
    state.page = 0;
    notify();
    refreshComparison();
    render();
});

render();

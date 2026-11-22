const { describe, it } = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

const filename = path.join(__dirname, "..", "Components", "rpmDisplay.js");
const source = fs.readFileSync(filename, "utf8");

class El {
    constructor(tag = "div") {
        this.tagName = tag;
        this.children = [];
        this.parent = null;
        this.textContent = "";
        this.className = "";
        this.listeners = {};
        this.scrollTop = 0;
        this.scrollHeight = 0;
        this.clientHeight = 0;
    }
    get firstElementChild() { return this.children[0] ?? null; }
    appendChild(child) { child.parent = this; this.children.push(child); return child; }
    remove() {
        if (!this.parent) return;
        const i = this.parent.children.indexOf(this);
        if (i >= 0) this.parent.children.splice(i, 1);
        this.parent = null;
    }
    replaceChildren(...nodes) { this.children = []; nodes.forEach(n => this.appendChild(n)); }
    querySelector(selector) {
        assert.equal(selector, ".log-empty");
        return this.children.find(c => c.className === "log-empty") ?? null;
    }
    addEventListener(type, cb) { (this.listeners[type] ||= []).push(cb); }
    click() { return Promise.all((this.listeners.click || []).map(cb => cb())); }
}

const flush = () => new Promise(resolve => setImmediate(resolve));

/* Objects built inside the vm context have a different Object.prototype, which
 * deepStrictEqual rejects. A JSON round trip gives a plain outer-realm copy. */
const plain = value => JSON.parse(JSON.stringify(value));

function createHarness({ ready = true, backend = {}, parse } = {}) {
    const calls = [];
    const elements = new Map();
    const element = id => {
        if (!elements.has(id)) elements.set(id, new El());
        return elements.get(id);
    };
    const state = { listener: null };
    const documentListeners = [];
    const windowListeners = new Map();

    element("rpmStatus").textContent = "Not started";
    element("startRpmStream").textContent = "Start eRPM Stream";
    for (let i = 1; i <= 4; i++) element(`rpmMotor${i}`).textContent = "--";
    const empty = new El("p");
    empty.className = "log-empty";
    element("rpmList").appendChild(empty);

    const backendAPI = backend === null ? undefined : {
        async startStreaming(command) { calls.push(["startStreaming", command]); return true; },
        async stopStreaming() { calls.push(["stopStreaming"]); return true; },
        onStreamData(cb) { state.listener = cb; calls.push(["onStreamData"]); },
        offStreamData() { state.listener = null; calls.push(["offStreamData"]); },
        async saveLogFile(file) { calls.push(["saveLogFile", file]); return { canceled: false }; },
        ...backend
    };

    const context = {
        window: { backendAPI, addEventListener: (type, cb) => windowListeners.set(type, cb) },
        document: {
            getElementById: element,
            createElement: tag => new El(tag),
            addEventListener: (type, cb) => documentListeners.push([type, cb])
        },
        console,
        showError: message => calls.push(["showError", message])
    };
    vm.createContext(context);
    vm.runInContext(source, context, { filename });
    vm.runInContext("globalThis.hooks = { RPM_CONFIG, rpmState };", context);
    context.hooks.RPM_CONFIG.ready = ready;
    if (parse) context.rpmParsePacket = parse;   /* function declarations are globals, so this overrides it */

    return {
        calls, context, element, state, hooks: context.hooks,
        async start() {
            documentListeners.filter(([t]) => t === "DOMContentLoaded").forEach(([, cb]) => cb());
            await flush();
        },
        click: id => element(id).click(),
        emit: packet => state.listener?.(packet),
        pagehide: () => windowListeners.get("pagehide")(),
        count: name => calls.filter(c => c[0] === name).length,
        errors: () => calls.filter(c => c[0] === "showError").map(c => c[1]),
        rows: () => element("rpmList").children.filter(c => c.className.startsWith("log-entry")),
        readouts: () => [1, 2, 3, 4].map(i => element(`rpmMotor${i}`).textContent)
    };
}

async function startHarness(options) {
    const harness = createHarness(options);
    await harness.start();
    return harness;
}

const SAMPLE = { rpm: [1000, 2000.4, 3000, 4000] };
const sampleParser = () => SAMPLE;

describe("Live motor eRPM - starting and stopping", () => {
    it("explains that it is not hooked up and sends nothing", async () => {
        const harness = await startHarness({ ready: false });

        await harness.click("startRpmStream");

        assert.equal(harness.errors().length, 1);
        assert.match(harness.errors()[0], /not hooked up yet/);
        assert.equal(harness.count("startStreaming"), 0);
    });

    it("starts the stream and switches the button and status", async () => {
        const harness = await startHarness();

        await harness.click("startRpmStream");

        assert.deepEqual(harness.calls.find(c => c[0] === "startStreaming"), ["startStreaming", "StartERPMStream"]);
        assert.ok(harness.state.listener);
        assert.equal(harness.element("startRpmStream").textContent, "Stop eRPM Stream");
        assert.equal(harness.element("rpmStatus").textContent, "Streaming");
        assert.equal(harness.hooks.rpmState.streaming, true);
        assert.deepEqual(harness.errors(), []);
    });

    it("shows an error and stays stopped when the stream cannot start", async () => {
        for (const result of [false, { ERROR: "busy" }]) {
            const harness = await startHarness({ backend: { startStreaming: async () => result } });

            await harness.click("startRpmStream");

            assert.match(harness.errors()[0], /^Could not start the eRPM stream/);
            assert.equal(harness.state.listener, null);
            assert.equal(harness.element("startRpmStream").textContent, "Start eRPM Stream");
            assert.equal(harness.hooks.rpmState.streaming, false);
        }
    });

    it("shows an error when the streaming API is missing", async () => {
        for (const backend of [null, { startStreaming: undefined }]) {
            const harness = await startHarness({ backend });

            await harness.click("startRpmStream");

            assert.deepEqual(harness.errors(), ["Backend API not available."]);
        }
    });

    it("stops the stream on the second click", async () => {
        const harness = await startHarness();
        await harness.click("startRpmStream");

        await harness.click("startRpmStream");

        assert.equal(harness.count("stopStreaming"), 1);
        assert.equal(harness.state.listener, null);
        assert.equal(harness.element("startRpmStream").textContent, "Start eRPM Stream");
        assert.equal(harness.element("rpmStatus").textContent, "Stopped");
        assert.equal(harness.hooks.rpmState.streaming, false);
    });

    it("still resets the page when stopping fails", async () => {
        const harness = await startHarness({ backend: { stopStreaming: async () => { throw new Error("port gone"); } } });
        await harness.click("startRpmStream");

        await harness.click("startRpmStream");

        assert.deepEqual(harness.errors(), ["port gone"]);
        assert.equal(harness.hooks.rpmState.streaming, false);
        assert.equal(harness.element("startRpmStream").textContent, "Start eRPM Stream");
    });

    it("ignores repeat clicks while a start is in progress", async () => {
        let release;
        let starts = 0;
        const gate = new Promise(resolve => { release = resolve; });
        const harness = await startHarness({
            backend: { startStreaming: () => { starts++; return gate; } }
        });

        const first = harness.click("startRpmStream");
        await flush();
        await harness.click("startRpmStream");
        assert.equal(starts, 1);

        release(true);
        await first;
        assert.equal(harness.hooks.rpmState.streaming, true);
    });
});

describe("Live motor eRPM - packets", () => {
    it("ignores packets that are not eRPM data", async () => {
        const harness = await startHarness();
        await harness.click("startRpmStream");

        harness.emit({ anything: 1 });

        assert.equal(harness.rows().length, 0);
        assert.deepEqual(harness.readouts(), ["--", "--", "--", "--"]);
        assert.ok(harness.element("rpmList").querySelector(".log-empty"));
    });

    it("parses the firmware ERPM packet, as an object or a JSON string", async () => {
        const harness = await startHarness();
        const packet = {
            name: "ERPM Data",
            ERPM: {
                "Motor 1": { erpm: 100 }, "Motor 2": { erpm: 200 },
                "Motor 3": { erpm: 300 }, "Motor 4": { erpm: 400 }
            }
        };

        assert.deepEqual(plain(harness.context.rpmParsePacket(packet)), { rpm: [100, 200, 300, 400] });
        assert.deepEqual(plain(harness.context.rpmParsePacket(JSON.stringify(packet))), { rpm: [100, 200, 300, 400] });
    });

    it("returns NaN for a motor that is missing from the packet", async () => {
        const harness = await startHarness();
        const packet = { name: "ERPM Data", ERPM: { "Motor 1": { erpm: 100 } } };

        const { rpm } = harness.context.rpmParsePacket(packet);

        assert.equal(rpm[0], 100);
        assert.ok([1, 2, 3].every(i => Number.isNaN(rpm[i])));
    });

    it("ignores packets that are not ERPM data when parsing", async () => {
        const harness = await startHarness();

        assert.equal(harness.context.rpmParsePacket({ Started: "True" }), null);
        assert.equal(harness.context.rpmParsePacket("not json"), null);
        assert.equal(harness.context.rpmParsePacket(null), null);
    });

    it("shows the readouts and adds a row for each reading", async () => {
        const harness = await startHarness({ parse: sampleParser });
        await harness.click("startRpmStream");

        harness.emit({});

        assert.deepEqual(harness.readouts(), ["1,000", "2,000", "3,000", "4,000"]);
        const [row] = harness.rows();
        assert.equal(harness.rows().length, 1);
        assert.equal(row.className, "log-entry log-info src-fw");
        assert.deepEqual(row.children.map(c => c.textContent).slice(1),
            ["FW", "eRPM", "M1 1000 | M2 2000.4 | M3 3000 | M4 4000"]);
        assert.match(row.children[0].textContent, /^\d\d:\d\d:\d\d\.\d{3}$/);
        assert.equal(harness.element("rpmList").querySelector(".log-empty"), null);
    });

    it("shows dashes for values that are not numbers", async () => {
        const harness = await startHarness({ parse: () => ({ rpm: [NaN, 5, undefined, "x"] }) });
        await harness.click("startRpmStream");

        harness.emit({});

        assert.deepEqual(harness.readouts(), ["--", "5", "--", "--"]);
    });

    it("ignores readings without a list of values", async () => {
        for (const parse of [() => null, () => ({}), () => ({ rpm: "1,2,3,4" })]) {
            const harness = await startHarness({ parse });
            await harness.click("startRpmStream");

            harness.emit({});

            assert.equal(harness.rows().length, 0);
        }
    });

    it("keeps only the newest rows once the maximum is exceeded", async () => {
        let n = 0;
        const harness = await startHarness({ parse: () => ({ rpm: [++n, 0, 0, 0] }) });
        harness.hooks.RPM_CONFIG.maxRows = 3;
        await harness.click("startRpmStream");

        for (let i = 0; i < 5; i++) harness.emit({});

        assert.equal(harness.rows().length, 3);
        assert.equal(harness.rows()[0].children[3].textContent, "M1 3 | M2 0 | M3 0 | M4 0");
        assert.equal(harness.hooks.rpmState.report.length, 3);
    });
});

describe("Live motor eRPM - saving and clearing", () => {
    it("shows an error and saves nothing when there is no data", async () => {
        const harness = await startHarness();

        await harness.click("saveRpmLog");

        assert.deepEqual(harness.errors(), ["There is no eRPM data to save. Start the eRPM stream first."]);
        assert.equal(harness.count("saveLogFile"), 0);
    });

    it("saves each reading in the log line format", async () => {
        const harness = await startHarness({ parse: sampleParser });
        await harness.click("startRpmStream");
        harness.emit({});
        harness.emit({});

        await harness.click("saveRpmLog");

        const [, file] = harness.calls.find(c => c[0] === "saveLogFile");
        assert.match(file.defaultFileName, /^oscar-erpm-log-.*\.txt$/);
        const lines = file.content.trim().split("\n");
        assert.equal(lines.length, 2);
        assert.match(lines[0], /^\[\d\d:\d\d:\d\d\.\d{3}\] \[FW\] \[eRPM\] M1 1000 \| M2 2000\.4 \| M3 3000 \| M4 4000$/);
        assert.deepEqual(harness.errors(), []);
    });

    it("reports a failure to write the file", async () => {
        const harness = await startHarness({
            parse: sampleParser,
            backend: { saveLogFile: async () => { throw new Error("Disk full"); } }
        });
        await harness.click("startRpmStream");
        harness.emit({});

        await harness.click("saveRpmLog");

        assert.deepEqual(harness.errors(), ["Disk full"]);
    });

    it("clears the list, the readouts and the saved data", async () => {
        const harness = await startHarness({ parse: sampleParser });
        await harness.click("startRpmStream");
        harness.emit({});

        await harness.click("clearRpmLog");

        assert.equal(harness.rows().length, 0);
        assert.equal(harness.element("rpmList").children[0].textContent, "No eRPM data yet. Press Start eRPM Stream.");
        assert.deepEqual(harness.readouts(), ["--", "--", "--", "--"]);
        await harness.click("saveRpmLog");
        assert.equal(harness.count("saveLogFile"), 0);
    });
});

describe("Live motor eRPM - page close", () => {
    it("stops the stream when the page is hidden while streaming", async () => {
        const harness = await startHarness();
        await harness.click("startRpmStream");

        harness.pagehide();

        assert.equal(harness.count("stopStreaming"), 1);
        assert.equal(harness.state.listener, null);
    });

    it("does nothing when the page is hidden and no stream is running", async () => {
        const harness = await startHarness();

        harness.pagehide();

        assert.equal(harness.count("stopStreaming"), 0);
    });
});
const { describe, it } = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");
const { performance } = require("node:perf_hooks");

const appRoot = path.join(__dirname, "..");

/* Supports the selector forms the Error Logging scripts use:
 * tag, .class, [attr], [attr='value'] and :not(.class), combined in one compound selector. */
function matchesSelector(element, selector) {
    const exclusions = [...selector.matchAll(/:not\(\.([\w-]+)\)/g)].map(match => match[1]);
    if (exclusions.some(name => element.classList.contains(name))) return false;

    const base = selector.replace(/:not\([^)]*\)/g, "");
    const tokens = base.match(/\[[^\]]+\]|\.[\w-]+|^[a-zA-Z][\w-]*/g) || [];
    return tokens.every(token => {
        if (token.startsWith(".")) return element.classList.contains(token.slice(1));
        if (token.startsWith("[")) {
            const [, name, value] = token.match(/^\[([\w-]+)(?:=['"]?([^'"\]]*)['"]?)?\]$/);
            const actual = name.startsWith("data-")
                ? element.dataset[name.slice(5).replace(/-([a-z])/g, (_, letter) => letter.toUpperCase())]
                : element[name];
            return value === undefined ? actual !== undefined : String(actual) === value;
        }
        return element.tagName.toLowerCase() === token.toLowerCase();
    });
}

class MockElement {
    constructor(tagName = "div", { className = "", dataset = {}, type = "" } = {}) {
        this.tagName = tagName.toUpperCase();
        this.type = type;
        this.dataset = { ...dataset };
        this.children = [];
        this.parentElement = null;
        this.listeners = new Map();
        this.textContent = "";
        this.value = "";
        this.checked = false;
        this.disabled = false;
        this.scrollTop = 0;
        this.scrollHeight = 0;
        this.clientHeight = 0;
        this.innerHTMLWrites = [];

        const classes = new Set(className.split(/\s+/).filter(Boolean));
        this.classList = {
            values: classes,
            add: name => classes.add(name),
            remove: name => classes.delete(name),
            contains: name => classes.has(name),
            toggle: (name, force) => {
                const on = force ?? !classes.has(name);
                if (on) classes.add(name); else classes.delete(name);
                return on;
            }
        };
    }

    get className() { return [...this.classList.values].join(" "); }
    set className(value) {
        this.classList.values.clear();
        String(value).split(/\s+/).filter(Boolean).forEach(name => this.classList.values.add(name));
    }

    get innerHTML() { return ""; }
    set innerHTML(value) {
        this.innerHTMLWrites.push(value);
        this.children = [];
    }

    get firstElementChild() { return this.children[0] ?? null; }
    get childElementCount() { return this.children.length; }

    addEventListener(type, callback, options = {}) {
        const entries = this.listeners.get(type) || [];
        entries.push({ callback, once: !!options.once });
        this.listeners.set(type, entries);
    }

    removeEventListener(type, callback) {
        this.listeners.set(type, (this.listeners.get(type) || []).filter(entry => entry.callback !== callback));
    }

    dispatch(type, event = {}) {
        const entries = [...(this.listeners.get(type) || [])];
        return Promise.all(entries.map(entry => {
            if (entry.once) this.removeEventListener(type, entry.callback);
            return entry.callback({ type, target: this, ...event });
        }));
    }

    click() { return this.dispatch("click"); }

    adopt(nodes) { nodes.forEach(node => { node.parentElement = this; }); }

    appendChild(child) {
        const nodes = child.isFragment ? child.children.splice(0) : [child];
        this.adopt(nodes);
        this.children.push(...nodes);
        return child;
    }

    append(...nodes) { nodes.forEach(node => this.appendChild(node)); }

    prepend(child) {
        const nodes = child.isFragment ? child.children.splice(0) : [child];
        this.adopt(nodes);
        this.children.unshift(...nodes);
    }

    remove() {
        if (this.parentElement) {
            const index = this.parentElement.children.indexOf(this);
            if (index >= 0) this.parentElement.children.splice(index, 1);
        }
        this.parentElement = null;
    }

    replaceChildren(...nodes) {
        this.children = [];
        nodes.forEach(node => this.appendChild(node));
    }

    querySelectorAll(selector) {
        const found = [];
        const walk = node => node.children.forEach(child => {
            if (matchesSelector(child, selector)) found.push(child);
            walk(child);
        });
        walk(this);
        return found;
    }

    querySelector(selector) { return this.querySelectorAll(selector)[0] ?? null; }
}

// Harness
const SCRIPTS = ["log.js", "logShared.js", "integrationTests.js", "flightLogs.js", "firmwareTests.js"].map(file => {
    const filename = path.join(appRoot, "Components", file);
    return { filename, source: fs.readFileSync(filename, "utf8") };
});

const flush = () => new Promise(resolve => setImmediate(resolve));

const DEFAULT_TEST_GROUPS = { settings: true, streaming: true, calibration: false, motors: false };

function createHarness({
    history = [],
    backend = {},
    forwardLogs = true,
    callLogs = null,
    responses = {},
    patches = {},
    groups = {},
    dialogChoice = "confirm"
} = {}) {
    const calls = [];
    const downloads = [];
    const blobsByUrl = new Map();
    const documentListeners = new Map();
    const windowListeners = new Map();
    const registered = { logCallback: null };
    const elements = new Map();
    let hooks = null;

    const element = id => {
        if (!elements.has(id)) elements.set(id, new MockElement("div"));
        return elements.get(id);
    };
    const emitLog = entry => registered.logCallback?.(entry);

    /* ----- backend ----- */
    const defaultResponse = command => {
        const test = hooks.INTEGRATION_TESTS.find(candidate => candidate.command === command);
        if (!test || test.expectError) return { ERROR: `Unknown command ${command}` };

        const body = {};
        for (const spec of test.expect || []) {
            const eq = spec.indexOf("=");
            if (eq === -1) body[spec] = "1";
            else body[spec.slice(0, eq)] = spec.slice(eq + 1);
        }
        return body;
    };

    const emitCallLogs = (command, result) => {
        const attempts = callLogs[command] ?? 1;
        for (let n = 1; n <= attempts; n++) {
            emitLog({ source: "SW", level: "INFO", message: `Attempt ${n}...` });
        }
        emitLog(result == null
            ? { source: "SW", level: "ERROR", message: "All retries failed" }
            : { source: "SW", level: "INFO", message: "Valid response received" });
        emitLog({ source: "SW", level: "TIMING", message: "Timing: total 1.0 ms" });
    };

    const respond = (api, command, payload) => {
        calls.push(api === "populateAll" ? [api, command] : [api, command, payload]);

        let result;
        if (Object.prototype.hasOwnProperty.call(responses, command)) {
            const configured = responses[command];
            result = typeof configured === "function" ? configured() : configured;
        } else {
            result = defaultResponse(command);
            if (patches[command]) Object.assign(result, patches[command]);
        }
        if (callLogs) emitCallLogs(command, result);
        return result;
    };

    const backendAPI = backend === null ? undefined : {
        async getLogHistory() { return history; },
        async saveLogFile(file) {
            calls.push(["saveLogFile", JSON.parse(JSON.stringify(file))]);
            return { canceled: false };
        },
        offLogData() { calls.push(["offLogData"]); },
        async populateAll(command) { return respond("populateAll", command); },
        async updateValue(command, payload) { return respond("updateValue", command, payload); },
        ...(forwardLogs ? { onLogData: callback => { registered.logCallback = callback; } } : {}),
        ...backend
    };

    /* ----- page elements ----- */
    const logList = element("logList");

    const filterBoxes = [];
    for (const [kind, values] of [["source", ["SW", "FW"]], ["level", ["INFO", "TIMING", "WARNING", "ERROR"]]]) {
        for (const value of values) {
            const box = new MockElement("input", { type: "checkbox", dataset: { filter: kind } });
            box.value = value;
            box.checked = true;
            filterBoxes.push(box);
        }
    }
    element("logFilterPanel").querySelectorAll = selector => {
        assert.equal(selector, "input[type='checkbox'][data-filter]");
        return filterBoxes;
    };
    const filterBox = (kind, value) =>
        filterBoxes.find(box => box.dataset.filter === kind && box.value === value);
    const setFilter = (kind, value, checked) => {
        const box = filterBox(kind, value);
        box.checked = checked;
        return box.dispatch("change");
    };

    const options = element("integrationOptions");
    const readBox = new MockElement("input", { type: "checkbox" });
    readBox.checked = true;
    readBox.disabled = true;
    options.appendChild(readBox);
    const groupBoxes = {};
    for (const [group, checked] of Object.entries({ ...DEFAULT_TEST_GROUPS, ...groups })) {
        const box = new MockElement("input", { type: "checkbox", dataset: { testGroup: group } });
        box.checked = checked;
        options.appendChild(box);
        groupBoxes[group] = box;
    }

    const makeDialog = id => {
        const created = element(id);
        const confirmButton = new MockElement("button");
        const cancelButton = new MockElement("button");
        created.shownCount = 0;
        created.querySelectorAll = selector => {
            if (selector === "[data-dialog-confirm]") return [confirmButton];
            if (selector === "[data-dialog-cancel]") return [cancelButton];
            return [];
        };
        created.showModal = () => {
            created.shownCount++;
            (dialogChoice === "confirm" ? confirmButton : cancelButton).click();
        };
        created.close = returnValue => {
            created.returnValue = returnValue;
            return created.dispatch("close");
        };
        return created;
    };
    const dialog = makeDialog("integrationConfirmDialog");
    const clearDialog = makeDialog("clearFlightLogsDialog");

    element("integrationTestStatus").textContent = "Not run";
    element("firmwareTestStatus").textContent = "Not run";
    element("flightLogStorageView").value = "bytes";
    element("flightLogList").appendChild(new MockElement("p", { className: "log-empty" }));
    for (const id of ["integrationTestResults", "firmwareTestResults"]) {
        element(id).appendChild(new MockElement("p", { className: "log-empty" }));
    }

    /* ----- globals the scripts expect ----- */
    class MockBlob {
        constructor(parts, blobOptions) {
            this.text = parts.join("");
            this.type = blobOptions?.type;
        }
    }
    const URL = {
        createObjectURL(blob) {
            const url = `blob:mock-${blobsByUrl.size + 1}`;
            blobsByUrl.set(url, blob);
            return url;
        },
        revokeObjectURL() { }
    };

    const document = {
        body: new MockElement("body"),
        getElementById: element,
        querySelectorAll(selector) {
            const [first, ...rest] = selector.split(" ");
            assert.ok(first.startsWith("#"), `unsupported document selector: ${selector}`);
            return element(first.slice(1)).querySelectorAll(rest.join(" "));
        },
        createElement(tag) {
            const created = new MockElement(tag);
            if (tag === "a") {
                created.click = () => {
                    downloads.push({
                        download: created.download,
                        content: blobsByUrl.get(created.href)?.text
                    });
                };
            }
            return created;
        },
        createDocumentFragment() {
            const fragment = new MockElement("fragment");
            fragment.isFragment = true;
            return fragment;
        },
        addEventListener(type, callback) {
            documentListeners.set(type, [...(documentListeners.get(type) || []), callback]);
        }
    };
    const window = {
        backendAPI,
        addEventListener(type, callback) { windowListeners.set(type, callback); }
    };

    const context = {
        window,
        document,
        console,
        performance,
        URL,
        Blob: MockBlob,
        setTimeout: (callback, ms) => {
            const timer = setTimeout(callback, ms);
            /* Only the long URL-revoke timer is unref'd; short waits must keep the loop alive */
            if (ms >= 1000) timer.unref?.();
            return timer;
        },
        showError: message => calls.push(["showError", message])
    };

    /* Each script runs under its real path so the CI coverage report attributes lines to
     * Components/log.js etc. Scripts in one context share top-level const/let, like <script> tags. */
    vm.createContext(context);
    for (const { filename, source } of SCRIPTS) vm.runInContext(source, context, { filename });
    vm.runInContext(
        `globalThis.errorLoggingTestHooks = {
            MAX_LOG_ENTRIES, INTEGRATION_TESTS, itState, itGetEnabledGroups, FLIGHT_LOG_CONFIG, flState,
            flDeps, FL_EMPTY_USAGE, FL_CLEAR_MAX_POLLS, FW_TEST_CONFIG
        };`,
        context,
        { filename: "errorLogging-hooks.js" }
    );
    hooks = context.errorLoggingTestHooks;

    /** The page now reads storage on open when the flight log commands are ready, so keep
     * them off for every test except the flight log ones (startFlightHarness turns them on),
     * and never wait real seconds while polling. 
     */
    hooks.FLIGHT_LOG_CONFIG.ready = false;
    hooks.flDeps.sleep = async () => {};

    return {
        calls, downloads, context, hooks, element, emitLog, logList, dialog, clearDialog, windowListeners, groupBoxes,
        filterBox, setFilter,
        click: id => element(id).click(),
        flush,
        async start() {
            (documentListeners.get("DOMContentLoaded") || []).forEach(callback => callback());
            await flush();
        },
        errors: () => calls.filter(([name]) => name === "showError").map(([, message]) => message),
        commands: () => calls
            .filter(([name]) => name === "populateAll" || name === "updateValue")
            .map(([, command]) => command)
    };
}

async function startHarness(options) {
    const harness = createHarness(options);
    await harness.start();
    return harness;
}

/* Integration tests wait for backend log lines when onLogData exists, so unless a test
 * is about that, run them without log forwarding and with streaming off (it samples for 2 s). */
async function startIntegrationHarness(options = {}) {
    return startHarness({
        forwardLogs: false,
        ...options,
        groups: { streaming: false, ...options.groups }
    });
}

// Helpers

function entryOf(message, extra = {}) {
    return { source: "SW", level: "INFO", timestamp: "10:00:00.000", message, ...extra };
}

function readRows(list) {
    return list.children
        .filter(row => row.classList.contains("log-entry"))
        .map(row => ({
            time: row.children[0].textContent,
            source: row.children[1].textContent,
            tag: row.children[2].textContent,
            text: row.children[3].textContent,
            severity: ["info", "warning", "error"].find(level => row.classList.contains(`log-${level}`)),
            hidden: row.classList.contains("log-filtered-out"),
            row
        }));
}

const messagesOf = list => readRows(list).map(row => row.text);
const visibleMessagesOf = list => readRows(list).filter(row => !row.hidden).map(row => row.text);

const CALIBRATION_COMMANDS = [
    "GetAccelCal", "GetGyroCal", "GetMagCal", "GetSetAngleMode",
    "SetStickMin", "SetStickCenter", "SetStickMax", "GetResetCalToDefault"
];
const MOTOR_COMMANDS = [
    "SetMotorStop", "ReleaseMotorStop", "SetMotorControlEnable",
    "SetMotorOneThrottle", "SetMotorTwoThrottle", "SetMotorThreeThrottle", "SetMotorFourThrottle",
    "SetMotorThrottleMaster", "SetUARTTelemetryLineEnabled", "SetUARTTelemetryLineDisabled",
    "SetMotorsRevered", "SetMotorsDefault", "SetMotorControlDisable"
];

function emitSampleEntries(harness) {
    harness.emitLog(entryOf("a", { source: "SW", level: "INFO" }));
    harness.emitLog(entryOf("b", { source: "FW", level: "ERROR" }));
    harness.emitLog(entryOf("c", { source: "SW", level: "WARNING" }));
    harness.emitLog(entryOf("d", { source: "FW", level: "TIMING" }));
}

// Ground Station Debug Log

describe("Ground Station Debug Log - history and live events", () => {
    it("loads existing history and appends live events after it", async () => {
        const harness = await startHarness({
            history: [entryOf("old one"), JSON.stringify(entryOf("old two", { source: "FW" }))]
        });
        assert.deepEqual(messagesOf(harness.logList), ["old one", "old two"]);

        harness.emitLog(entryOf("live one"));
        harness.emitLog(JSON.stringify(entryOf("live two")));

        assert.deepEqual(messagesOf(harness.logList), ["old one", "old two", "live one", "live two"]);
    });

    it("keeps history above live entries that arrive while it is still loading", async () => {
        let release;
        const pending = new Promise(resolve => { release = resolve; });
        const harness = await startHarness({ backend: { getLogHistory: () => pending } });

        harness.emitLog(entryOf("live while loading"));
        release([entryOf("from history")]);
        await harness.flush();

        assert.deepEqual(messagesOf(harness.logList), ["from history", "live while loading"]);
    });

    it("ignores a history response that is not a list", async () => {
        const harness = await startHarness({ backend: { getLogHistory: async () => null } });
        assert.equal(harness.logList.childElementCount, 0);
        assert.deepEqual(harness.errors(), []);
    });

    it("stops listening for log events when the page unloads", async () => {
        const harness = await startHarness();
        harness.windowListeners.get("beforeunload")();
        assert.ok(harness.calls.some(([name]) => name === "offLogData"));
    });
});

describe("Ground Station Debug Log - row content", () => {
    it("shows the timestamp, source, level, and message of a valid entry", async () => {
        const harness = await startHarness();
        harness.emitLog({ source: "fw", level: "warning", timestamp: "12:00:01.250", message: "Low voltage" });

        const [row] = readRows(harness.logList);
        assert.equal(row.time, "12:00:01.250");
        assert.equal(row.source, "FW");
        assert.equal(row.tag, "WARNING");
        assert.equal(row.text, "Low voltage");
        assert.equal(row.severity, "warning");
        assert.equal(row.row.classList.contains("src-fw"), true);
        assert.equal(row.row.dataset.source, "FW");
        assert.equal(row.row.dataset.level, "WARNING");
    });

    it("accepts the timestamp key older backend builds emitted with stray spaces", async () => {
        const harness = await startHarness();
        harness.emitLog({ source: "SW", level: "INFO", " timestamp ": "09:30:00.000", message: "legacy" });
        assert.equal(readRows(harness.logList)[0].time, "09:30:00.000");
    });

    it("fills in defaults for missing fields", async () => {
        const harness = await startHarness();
        harness.emitLog({});

        const [row] = readRows(harness.logList);
        assert.deepEqual(
            { time: row.time, source: row.source, tag: row.tag, text: row.text, severity: row.severity },
            { time: "", source: "SW", tag: "INFO", text: "", severity: "info" }
        );
    });

    it("falls back to a plain SW INFO row for malformed entries", async () => {
        const harness = await startHarness();
        for (const malformed of ["plain text", "{broken json", "42", null]) harness.emitLog(malformed);

        const rows = readRows(harness.logList);
        assert.deepEqual(rows.map(row => row.text), ["plain text", "{broken json", "42", "null"]);
        for (const row of rows) {
            assert.equal(row.time, "");
            assert.equal(row.source, "SW");
            assert.equal(row.tag, "INFO");
            assert.equal(row.severity, "info");
        }
    });

    it("shows unknown sources and levels without special styling", async () => {
        const harness = await startHarness();
        harness.emitLog({ source: "zz", level: "debug", message: "odd" });

        const [row] = readRows(harness.logList);
        assert.equal(row.source, "ZZ");
        assert.equal(row.tag, "DEBUG");
        assert.equal(row.severity, "info");
        assert.deepEqual([...row.row.classList.values].filter(name => name.startsWith("src-")), []);
    });
});

describe("Ground Station Debug Log - text, not HTML", () => {
    it("renders message and timestamp content as plain text", async () => {
        const harness = await startHarness();
        const payloads = [
            "<img src=x onerror=alert(1)>",
            "<script>alert('x')</script>",
            "&lt;b&gt;bold&lt;/b&gt;"
        ];
        payloads.forEach(payload => harness.emitLog({ source: "FW", level: "INFO", timestamp: "<i>t</i>", message: payload }));

        const rows = readRows(harness.logList);
        assert.deepEqual(rows.map(row => row.text), payloads);
        for (const { row } of rows) {
            assert.equal(row.children.length, 4);                       /* only the four field spans */
            assert.equal(row.children[0].textContent, "<i>t</i>");
            assert.equal(row.innerHTMLWrites.length, 0);
            row.children.forEach(span => {
                assert.equal(span.children.length, 0);
                assert.equal(span.innerHTMLWrites.length, 0);
            });
        }
    });

    it("renders history entries as plain text too", async () => {
        const harness = await startHarness({ history: [entryOf("<b>history</b>")] });
        const [{ row, text }] = readRows(harness.logList);
        assert.equal(text, "<b>history</b>");
        assert.equal(row.children[3].children.length, 0);
    });
});

describe("Ground Station Debug Log - filters", () => {
    it("hides and shows rows by source", async () => {
        const harness = await startHarness();
        emitSampleEntries(harness);

        await harness.setFilter("source", "FW", false);
        assert.deepEqual(visibleMessagesOf(harness.logList), ["a", "c"]);

        await harness.setFilter("source", "FW", true);
        assert.deepEqual(visibleMessagesOf(harness.logList), ["a", "b", "c", "d"]);
    });

    it("hides and shows rows by level", async () => {
        const harness = await startHarness();
        emitSampleEntries(harness);

        await harness.setFilter("level", "INFO", false);
        await harness.setFilter("level", "TIMING", false);
        assert.deepEqual(visibleMessagesOf(harness.logList), ["b", "c"]);

        await harness.setFilter("level", "INFO", true);
        assert.deepEqual(visibleMessagesOf(harness.logList), ["a", "b", "c"]);
    });

    it("requires a row to pass both the source and the level filter", async () => {
        const harness = await startHarness();
        emitSampleEntries(harness);

        await harness.setFilter("source", "FW", false);
        await harness.setFilter("level", "WARNING", false);
        assert.deepEqual(visibleMessagesOf(harness.logList), ["a"]);
    });

    it("applies the current filter to entries that arrive later", async () => {
        const harness = await startHarness();
        await harness.setFilter("source", "FW", false);

        harness.emitLog(entryOf("from firmware", { source: "FW" }));
        harness.emitLog(entryOf("from software", { source: "SW" }));

        assert.equal(readRows(harness.logList)[0].hidden, true);
        assert.deepEqual(visibleMessagesOf(harness.logList), ["from software"]);
    });

    it("always shows entries with an unknown source or level", async () => {
        const harness = await startHarness();
        harness.emitLog({ source: "ZZ", level: "DEBUG", message: "odd" });
        for (const value of ["SW", "FW"]) await harness.setFilter("source", value, false);
        for (const value of ["INFO", "TIMING", "WARNING", "ERROR"]) await harness.setFilter("level", value, false);

        assert.deepEqual(visibleMessagesOf(harness.logList), ["odd"]);
    });

    it("restores every filter and every row when Reset is clicked", async () => {
        const harness = await startHarness();
        emitSampleEntries(harness);
        await harness.setFilter("source", "FW", false);
        await harness.setFilter("level", "ERROR", false);
        assert.notDeepEqual(visibleMessagesOf(harness.logList), ["a", "b", "c", "d"]);

        await harness.click("logFilterReset");

        for (const [kind, value] of [["source", "SW"], ["source", "FW"],
        ["level", "INFO"], ["level", "TIMING"], ["level", "WARNING"], ["level", "ERROR"]]) {
            assert.equal(harness.filterBox(kind, value).checked, true, `${kind} ${value}`);
        }
        assert.deepEqual(visibleMessagesOf(harness.logList), ["a", "b", "c", "d"]);

        harness.emitLog(entryOf("after reset", { source: "FW", level: "ERROR" }));
        assert.equal(visibleMessagesOf(harness.logList).includes("after reset"), true);
    });
});

describe("Ground Station Debug Log - size limit and auto-scroll", () => {
    it("drops the oldest live rows once the maximum is exceeded", async () => {
        const harness = await startHarness();
        const max = harness.hooks.MAX_LOG_ENTRIES;
        assert.equal(typeof max, "number");

        for (let i = 0; i <= max; i++) harness.emitLog(entryOf(`entry ${i}`));

        assert.equal(harness.logList.childElementCount, max);
        assert.equal(harness.logList.children[0].children[3].textContent, "entry 1");
        assert.equal(harness.logList.children[max - 1].children[3].textContent, `entry ${max}`);
    });

    it("keeps only the newest entries when the history is longer than the maximum", async () => {
        const probe = createHarness();
        const max = probe.hooks.MAX_LOG_ENTRIES;
        const history = Array.from({ length: max + 3 }, (_, i) => entryOf(`h${i}`));

        const harness = await startHarness({ history });

        assert.equal(harness.logList.childElementCount, max);
        assert.equal(harness.logList.children[0].children[3].textContent, "h3");
        assert.equal(harness.logList.children[max - 1].children[3].textContent, `h${max + 2}`);
    });

    it("scrolls to the new entry when the list is already at the bottom", async () => {
        const harness = await startHarness();
        Object.assign(harness.logList, { scrollHeight: 1000, clientHeight: 200, scrollTop: 800 });

        harness.emitLog(entryOf("new"));

        assert.equal(harness.logList.scrollTop, 1000);
    });

    it("keeps auto-scrolling when within the bottom threshold", async () => {
        const harness = await startHarness();
        /* 1000 - 770 - 200 = 30 px from the bottom */
        Object.assign(harness.logList, { scrollHeight: 1000, clientHeight: 200, scrollTop: 770 });

        harness.emitLog(entryOf("new"));

        assert.equal(harness.logList.scrollTop, 1000);
    });

    it("does not move the view when the user has scrolled up", async () => {
        const harness = await startHarness();
        Object.assign(harness.logList, { scrollHeight: 1000, clientHeight: 200, scrollTop: 100 });
        harness.emitLog(entryOf("new"));
        assert.equal(harness.logList.scrollTop, 100);

        /* 1000 - 750 - 200 = 50 px from the bottom, just past the threshold */
        harness.logList.scrollTop = 750;
        harness.emitLog(entryOf("newer"));
        assert.equal(harness.logList.scrollTop, 750);
    });
});

describe("Ground Station Debug Log - saving", () => {
    it("exports only the entries that are currently visible", async () => {
        const harness = await startHarness();
        harness.emitLog(entryOf("alpha", { timestamp: "t1", source: "SW", level: "INFO" }));
        harness.emitLog(entryOf("beta", { timestamp: "t2", source: "FW", level: "ERROR" }));
        harness.emitLog(entryOf("gamma", { timestamp: "", source: "SW", level: "WARNING" }));
        await harness.setFilter("source", "FW", false);

        await harness.click("saveGroundStationLogs");

        const [, file] = harness.calls.find(([name]) => name === "saveLogFile");
        assert.equal(file.content, "[t1] [SW] [INFO   ] alpha\n[SW] [WARNING] gamma\n");
        assert.match(file.defaultFileName, /^oscar-debug-log-.*\.txt$/);
        assert.deepEqual(harness.errors(), []);
    });

    it("exports every entry when no filter is active", async () => {
        const harness = await startHarness();
        emitSampleEntries(harness);

        await harness.click("saveGroundStationLogs");

        const [, file] = harness.calls.find(([name]) => name === "saveLogFile");
        assert.equal(file.content.trim().split("\n").length, 4);
    });

    it("shows an error and does not save when there are no entries", async () => {
        const harness = await startHarness();

        await harness.click("saveGroundStationLogs");

        assert.deepEqual(harness.errors(), ["There are no log entries to save."]);
        assert.equal(harness.calls.some(([name]) => name === "saveLogFile"), false);
    });

    it("shows an error and does not save when every entry is filtered out", async () => {
        const harness = await startHarness();
        harness.emitLog(entryOf("only", { source: "FW" }));
        await harness.setFilter("source", "FW", false);

        await harness.click("saveGroundStationLogs");

        assert.deepEqual(harness.errors(), ["There are no log entries to save."]);
        assert.equal(harness.calls.some(([name]) => name === "saveLogFile"), false);
    });

    it("stays quiet when the save dialog is canceled", async () => {
        const harness = await startHarness({
            backend: { saveLogFile: async () => ({ canceled: true }) }
        });
        harness.emitLog(entryOf("alpha"));

        await harness.click("saveGroundStationLogs");

        assert.deepEqual(harness.errors(), []);
    });

    it("reports a failure to write the file", async () => {
        const harness = await startHarness({
            backend: { saveLogFile: async () => { throw new Error("Disk full"); } }
        });
        harness.emitLog(entryOf("alpha"));

        await harness.click("saveGroundStationLogs");

        assert.deepEqual(harness.errors(), ["Disk full"]);
    });
});

// Integration tests                                                 

describe("Integration tests - group selection", () => {
    it("runs read and settings tests by default and keeps calibration and motor tests opt-in", async () => {
        const harness = await startIntegrationHarness();

        await harness.click("runIntegrationTests");

        const sent = harness.commands();
        for (const command of ["GetConnection", "GetHomePageData", "MinCellVoltage", "SetPilotName", "SetDroneName"]) {
            assert.ok(sent.includes(command), `${command} should run`);
        }
        for (const command of [...CALIBRATION_COMMANDS, ...MOTOR_COMMANDS]) {
            assert.equal(sent.includes(command), false, `${command} must not run by default`);
        }
        assert.equal(harness.dialog.shownCount, 0);
    });

    it("always runs the read group, even with every optional group unchecked", async () => {
        const harness = await startIntegrationHarness({ groups: { settings: false } });
        assert.deepEqual([...harness.hooks.itGetEnabledGroups()], ["read"]);

        await harness.click("runIntegrationTests");

        const sent = harness.commands();
        assert.ok(sent.includes("GetConnection"));
        assert.equal(sent.includes("MinCellVoltage"), false);
        assert.equal(sent.includes("SetPilotName"), false);
    });

    it("reports the enabled groups as the checkboxes are set", async () => {
        const harness = await startIntegrationHarness({ groups: { streaming: true, motors: true } });
        assert.deepEqual([...harness.hooks.itGetEnabledGroups()], ["read", "settings", "streaming", "motors"]);
    });

    it("asks for confirmation before running calibration and reset tests, then runs only those extras", async () => {
        const harness = await startIntegrationHarness({ groups: { calibration: true } });

        await harness.click("runIntegrationTests");

        assert.equal(harness.dialog.shownCount, 1);
        assert.equal(
            harness.element("integrationConfirmSummary").textContent,
            "Enabled groups that can change the drone: Calibration & reset."
        );
        const sent = harness.commands();
        for (const command of CALIBRATION_COMMANDS) assert.ok(sent.includes(command), `${command} should run`);
        for (const command of MOTOR_COMMANDS) assert.equal(sent.includes(command), false, `${command} must not run`);
        assert.ok(sent.indexOf("GetResetCalToDefault") > sent.indexOf("SetStickMax"), "destructive reset runs last");
    });

    it("asks for confirmation before running motor tests, then runs only those extras", async () => {
        const harness = await startIntegrationHarness({ groups: { motors: true } });

        await harness.click("runIntegrationTests");

        assert.equal(harness.dialog.shownCount, 1);
        assert.equal(
            harness.element("integrationConfirmSummary").textContent,
            "Enabled groups that can change the drone: Motors."
        );
        const sent = harness.commands();
        for (const command of MOTOR_COMMANDS) assert.ok(sent.includes(command), `${command} should run`);
        for (const command of CALIBRATION_COMMANDS) assert.equal(sent.includes(command), false, `${command} must not run`);
        assert.equal(sent[sent.length - 1], "SetMotorControlDisable", "motor tests end in a stopped state");
        assert.ok(harness.calls.some(call => call[0] === "updateValue" && call[1] === "SetMotorOneThrottle" && call[2] === "0"));
    });

    it("names both risky groups in the warning when both are enabled", async () => {
        const harness = await startIntegrationHarness({ groups: { calibration: true, motors: true } });

        await harness.click("runIntegrationTests");

        assert.equal(
            harness.element("integrationConfirmSummary").textContent,
            "Enabled groups that can change the drone: Calibration & reset and Motors."
        );
    });

    it("sends nothing when the warning is canceled", async () => {
        const harness = await startIntegrationHarness({
            groups: { calibration: true, motors: true },
            dialogChoice: "cancel"
        });

        await harness.click("runIntegrationTests");

        assert.equal(harness.dialog.shownCount, 1);
        assert.deepEqual(harness.commands(), []);
        assert.equal(harness.element("integrationTestStatus").textContent, "Not run");
        assert.equal(harness.hooks.itState.running, false);
        assert.equal(readRows(harness.element("integrationTestResults")).length, 0);
    });
});

describe("Integration tests - status and results", () => {
    const resultsOf = harness => readRows(harness.element("integrationTestResults"));
    const summaryRow = (rows, prefix) => rows.find(row => row.tag === "SUMMARY" && row.text.startsWith(prefix));

    it("shows passing results, an expected-error result, and a clean summary", async () => {
        const harness = await startIntegrationHarness();

        await harness.click("runIntegrationTests");

        const rows = resultsOf(harness);
        const connection = rows.find(row => row.text.startsWith('populateAll("GetConnection")'));
        assert.equal(connection.tag, "PASS");
        assert.equal(connection.severity, "info");

        const negative = rows.find(row => row.text.startsWith('updateValue("NotARealCommand"'));
        assert.equal(negative.tag, "PASS");
        assert.match(negative.text, /error returned as expected/);

        assert.match(summaryRow(rows, "Total").text, /^Total 12 \| Passed 12 \| Failed 0 \| Skipped 0 \| Run time /);
        assert.match(summaryRow(rows, "Expected-error test").text, /NotARealCommand.* - PASS$/);
        assert.ok(rows.some(row => row.text === "No failed calls."));
        assert.equal(harness.element("integrationTestStatus").textContent, "Complete - 12 passed, 0 failed, 0 skipped");
        assert.equal(harness.element("runIntegrationTests").textContent, "Run Integration Tests");
        assert.equal(harness.element("saveIntegrationResults").disabled, false);
        assert.equal(harness.element("integrationTestResults").querySelector(".log-empty"), null);
    });

    it("shows failures and skipped tests, and lists them in the summary", async () => {
        const harness = await startIntegrationHarness({
            responses: { GetHomePageData: { ERROR: "Controller offline" } }
        });

        await harness.click("runIntegrationTests");

        const rows = resultsOf(harness);
        const failed = rows.find(row => row.text.startsWith('populateAll("GetHomePageData")'));
        assert.equal(failed.tag, "FAIL");
        assert.equal(failed.severity, "error");
        assert.match(failed.text, /ERROR: Controller offline/);

        // The pilot/drone name round trips depend on GetHomePageData, so they are skipped, not sent
        const skipped = rows.filter(row => row.tag === "SKIP");
        assert.deepEqual(skipped.map(row => row.text), [
            'updateValue("SetPilotName", …) | skipped: GetHomePageData was not read successfully',
            'updateValue("SetDroneName", …) | skipped: GetHomePageData was not read successfully'
        ]);
        assert.ok(skipped.every(row => row.severity === "warning"));
        assert.equal(harness.commands().includes("SetPilotName"), false);

        assert.ok(rows.some(row => row.tag === "FAILED" && /GetHomePageData.*Controller offline/.test(row.text)));
        assert.equal(rows.filter(row => row.tag === "SKIPPED").length, 2);
        assert.equal(harness.element("integrationTestStatus").textContent, "Complete - 9 passed, 1 failed, 2 skipped");
    });

    it("fails a response that is missing an expected key", async () => {
        const harness = await startIntegrationHarness({
            responses: { GetFrimwareVersion: { Unrelated: 1 } }
        });

        await harness.click("runIntegrationTests");

        const row = resultsOf(harness).find(r => r.text.startsWith('populateAll("GetFrimwareVersion")'));
        assert.equal(row.tag, "FAIL");
        assert.match(row.text, /unexpected response: missing key "VersionNumber"/);
    });

    it("fails a response whose value differs from the expected one", async () => {
        const harness = await startIntegrationHarness({
            responses: { MinCellVoltage: { "SetMinCellVoltage": "Failed" } }
        });

        await harness.click("runIntegrationTests");

        const row = resultsOf(harness).find(r => r.text.startsWith('updateValue("MinCellVoltage"'));
        assert.equal(row.tag, "FAIL");
        assert.match(row.text, /"SetMinCellVoltage" is "Failed", expected "Done"/);
    });

    it("skips streaming tests when the streaming API is not exposed", async () => {
        const harness = await startIntegrationHarness({ groups: { streaming: true } });

        await harness.click("runIntegrationTests");

        const skipped = resultsOf(harness).filter(row => row.tag === "SKIP");
        assert.deepEqual(skipped.map(row => row.text), [
            "StartStreamingQuaternionData | skipped: streaming API not exposed by preload",
            "StartReceiverStreamData | skipped: streaming API not exposed by preload"
        ]);
        assert.equal(harness.element("integrationTestStatus").textContent, "Complete - 12 passed, 0 failed, 2 skipped");
    });

    it("flags calls that needed retries as warnings and counts them in the statistics", async () => {
        const harness = await startIntegrationHarness({
            forwardLogs: true,
            callLogs: { GetConnection: 2 }
        });

        await harness.click("runIntegrationTests");

        const rows = resultsOf(harness);
        const retried = rows.find(row => row.text.startsWith('populateAll("GetConnection")'));
        assert.equal(retried.tag, "PASS");
        assert.equal(retried.severity, "warning");
        assert.match(retried.text, /attempts 2 \| retries 1/);

        const clean = rows.find(row => row.text.startsWith('populateAll("GetHomePageData")'));
        assert.equal(clean.severity, "info");
        assert.match(clean.text, /attempts 1 \| retries 0/);

        assert.match(rows.find(row => row.text.startsWith("Retries:")).text, /^Retries: total 1 \|/);
        assert.match(rows.find(row => row.text.startsWith("USB communication accuracy")).text, /\(12\/13\)/);
    });
});

describe("Integration tests - saving results", () => {
    it("shows an error and downloads nothing when no tests have been run", async () => {
        const harness = await startIntegrationHarness();

        await harness.click("saveIntegrationResults");

        assert.deepEqual(harness.errors(), ["Run the integration tests first - there are no results to save."]);
        assert.deepEqual(harness.downloads, []);
    });

    it("downloads a text report of the last run", async () => {
        const harness = await startIntegrationHarness();
        await harness.click("runIntegrationTests");

        await harness.click("saveIntegrationResults");

        assert.deepEqual(harness.errors(), []);
        assert.equal(harness.downloads.length, 1);
        const [download] = harness.downloads;
        assert.match(download.download, /^oscar-integration-tests-\d{8}-\d{6}\.txt$/);
        assert.match(download.content, /^OSCAR Integration Test Report - /);
        assert.match(download.content, /\nGroups: read, settings\n/);
        assert.match(download.content, /\[PASS\] populateAll\("GetConnection"\)/);
        assert.match(download.content, /\[SUMMARY\] Total 12 \| Passed 12/);
    });

    it("does not save a report for a run that was canceled at the warning", async () => {
        const harness = await startIntegrationHarness({ groups: { motors: true }, dialogChoice: "cancel" });
        await harness.click("runIntegrationTests");

        await harness.click("saveIntegrationResults");

        assert.deepEqual(harness.errors(), ["Run the integration tests first - there are no results to save."]);
        assert.deepEqual(harness.downloads, []);
    });
});

// Connection failures

describe("Connection failures", () => {
    it("does not contact the controller or show a dialog just for opening the page", async () => {
        let controllerCalls = 0;
        const unreachable = async () => { controllerCalls++; throw new Error("controller unreachable"); };

        const harness = await startHarness({ backend: { populateAll: unreachable, updateValue: unreachable } });

        assert.equal(controllerCalls, 0);
        assert.deepEqual(harness.errors(), []);
        assert.equal(harness.dialog.shownCount, 0);
    });

    it("opens without errors even if the backend API is missing", async () => {
        const harness = await startHarness({ backend: null });

        assert.deepEqual(harness.errors(), []);
        assert.equal(harness.logList.childElementCount, 0);
    });

    it("keeps the Debug Log working while the controller is unreachable", async () => {
        const harness = await startHarness({
            backend: { populateAll: async () => null, updateValue: async () => null }
        });

        harness.emitLog(entryOf("still logging"));

        assert.deepEqual(messagesOf(harness.logList), ["still logging"]);
    });

    it("stops the integration tests after GetConnection gets no response", async () => {
        const harness = await startIntegrationHarness({ responses: { GetConnection: null } });

        await harness.click("runIntegrationTests");

        assert.deepEqual(harness.commands(), ["GetConnection"]);
        const rows = readRows(harness.element("integrationTestResults"));
        const failed = rows.find(row => row.text.startsWith('populateAll("GetConnection")'));
        assert.equal(failed.tag, "FAIL");
        assert.equal(failed.severity, "error");
        assert.match(failed.text, /No response \(null\)/);
        assert.ok(rows.some(row => row.text === "Device did not respond to GetConnection - remaining tests aborted."));
        assert.equal(harness.element("integrationTestStatus").textContent, "Aborted - 0 passed, 1 failed, 0 skipped");
        assert.equal(harness.hooks.itState.running, false);
        assert.equal(harness.element("runIntegrationTests").textContent, "Run Integration Tests");
        assert.deepEqual(harness.errors(), []);       /* reported in the results list, not a popup */
    });

    it("reports an exception from the controller call as a failure and aborts", async () => {
        const harness = await startIntegrationHarness({
            responses: { GetConnection: () => { throw new Error("USB unplugged"); } }
        });

        await harness.click("runIntegrationTests");

        const rows = readRows(harness.element("integrationTestResults"));
        const failed = rows.find(row => row.text.startsWith('populateAll("GetConnection")'));
        assert.equal(failed.tag, "FAIL");
        assert.match(failed.text, /Exception: USB unplugged/);
        assert.deepEqual(harness.commands(), ["GetConnection"]);
        assert.match(harness.element("integrationTestStatus").textContent, /^Aborted/);
    });

    it("shows an error only when a test run is attempted without a backend API", async () => {
        const harness = await startHarness({ backend: null });
        assert.deepEqual(harness.errors(), []);

        await harness.click("runIntegrationTests");

        assert.deepEqual(harness.errors(), ["Backend API not available - cannot run integration tests."]);
        assert.equal(harness.element("integrationTestStatus").textContent, "Not run");
        assert.equal(harness.hooks.itState.running, false);
    });

    it("reports a firmware test run that gets no reply in the results list", async () => {
        const harness = await startHarness({ backend: { updateValue: async () => null } });

        await harness.click("runFirmwareTests");

        const rows = readRows(harness.element("firmwareTestResults"));
        assert.equal(rows[0].tag, "FAIL");
        assert.equal(rows[0].severity, "error");
        assert.equal(rows[0].text, "RunFirmwareTests returned no response.");
        assert.equal(harness.element("firmwareTestStatus").textContent, "Failed - see the results list");
        assert.equal(harness.element("runFirmwareTests").disabled, false);
        assert.equal(harness.element("runFirmwareTests").textContent, "Run Firmware Tests");
        assert.deepEqual(harness.errors(), []);
    });

    it("reports a firmware test run without a backend API", async () => {
        const harness = await startHarness({ backend: null });

        await harness.click("runFirmwareTests");

        const rows = readRows(harness.element("firmwareTestResults"));
        assert.equal(rows[0].tag, "FAIL");
        assert.equal(rows[0].text, "Backend API not available.");
        assert.equal(harness.element("firmwareTestStatus").textContent, "Failed - see the results list");
    });
});

// Flight Logs

/* ----- helpers: build firmware-style records and a fake streaming backend ----- */
const hex2 = n => n.toString(16).padStart(2, "0").toUpperCase();

/* Record layout (8 bytes): level, subsystem, event, value, timestamp u32 little-endian */
const recordHex = (level, subsystem, event, value, ms) =>
    [level, subsystem, event, value, ms & 255, (ms >> 8) & 255, (ms >> 16) & 255, (ms >>> 24) & 255]
        .map(hex2).join("");

const packetOf = (...records) => ({
    name: "Flight Log Dump",
    log: { packet: 0, total: 1, records: records.length, data: records.join("") }
});

const REC_ERROR = recordHex(2, 0, 3, 7, 5000);      // ERROR   ESC: Bad CRC (value 7)        5.000s
const REC_WARN  = recordHex(1, 4, 1, 2, 9000);      // WARNING USBC: Invalid CRC (COM1)      9.000s
const REC_INFO  = recordHex(0, 4, 0, 1, 53451);     // INFO    USBC: Connection (value 1)   53.451s
const FLIGHT_PACKETS = [packetOf(REC_ERROR, REC_WARN), packetOf(REC_INFO)];
const EXPECTED_FLIGHT_ROWS = [
    { time: "5.000s",  source: "FW", tag: "ERROR",   text: "ESC: Bad CRC (value 7)" },
    { time: "9.000s",  source: "FW", tag: "WARNING", text: "USBC: Invalid CRC (COM1) (value 2)" },
    { time: "53.451s", source: "FW", tag: "INFO",    text: "USBC: Connection (value 1)" }
];

const OK_RESULT = { count: 3, status: 0, error: null };

/* Fake preload streaming API. Packets are pushed to the listener while dumpFlightLogs runs.
 * Pass `dump` to take full control (for example to wait on a promise). */
function flightBackend({ packets = FLIGHT_PACKETS, result = OK_RESULT, dump } = {}) {
    const state = { listener: null, dumps: [], offCalls: 0 };
    const backend = {
        onFlightLogPacket: callback => { state.listener = callback; },
        offFlightLogPacket: () => { state.listener = null; state.offCalls++; },
        dumpFlightLogs: async command => {
            state.dumps.push(command);
            if (dump) return dump(state);
            packets.forEach(packet => state.listener?.(packet));
            return result;
        }
    };
    return { backend, state };
}

const storageResponse = (used, total = 4096) => ({
    "Current Usage (in bytes)": used,
    "Total (in bytes)": total
});
const FLIGHT_BUTTONS = ["requestFlightLogs", "saveFlightLogs", "clearFlightLogs"];
const SIZE = "GetFlightLogsSize";

/* The harness leaves the flight log commands off; these tests switch them on before the page opens. */
async function startFlightHarness({ ready = true, ...options } = {}) {
    const harness = createHarness(options);
    harness.hooks.FLIGHT_LOG_CONFIG.ready = ready;
    await harness.start();
    return harness;
}

const flightRows = harness => readRows(harness.element("flightLogList"))
    .filter(row => !row.row.classList.contains("fl-stat"));
const statRows = harness => readRows(harness.element("flightLogList"))
    .filter(row => row.row.classList.contains("fl-stat"));
const plainRows = harness =>
    flightRows(harness).map(({ time, source, tag, text }) => ({ time, source, tag, text }));

describe("Flight Logs - storage display", () => {
    it("shows placeholders and sends nothing while the firmware commands are not hooked up", async () => {
        const harness = await startFlightHarness({ ready: false });

        assert.equal(harness.element("flightLogStorageBytes").textContent, "-- / -- bytes");
        assert.equal(harness.element("flightLogStoragePercent").textContent, "--%");
        assert.equal(harness.element("flightLogStorageBar").value, 0);
        assert.deepEqual(harness.commands(), []);
        assert.deepEqual(harness.errors(), []);
    });

    it("reads and shows the storage usage when the page opens", async () => {
        const harness = await startFlightHarness({ responses: { [SIZE]: storageResponse(1024) } });

        assert.deepEqual(harness.commands(), [SIZE]);
        assert.equal(harness.element("flightLogStorageBytes").textContent, "1,024 / 4,096 bytes");
        assert.equal(harness.element("flightLogStoragePercent").textContent, "25.0%");
        assert.equal(harness.element("flightLogStorageBar").value, 25);
    });

    it("caps the percentage and bar at 100%", async () => {
        const harness = await startFlightHarness({ responses: { [SIZE]: storageResponse(5000) } });

        assert.equal(harness.element("flightLogStoragePercent").textContent, "100.0%");
        assert.equal(harness.element("flightLogStorageBar").value, 100);
    });

    it("follows the display dropdown", async () => {
        const harness = await startFlightHarness({ ready: false });
        const panel = harness.element("flightLogStorage");
        const view = harness.element("flightLogStorageView");
        assert.equal(panel.dataset.view, "bytes");

        view.value = "percent";
        await view.dispatch("change");
        assert.equal(panel.dataset.view, "percent");

        view.value = "both";
        await view.dispatch("change");
        assert.equal(panel.dataset.view, "both");
    });

    it("stays quiet when the storage cannot be read on open", async () => {
        for (const response of [{ ERROR: "offline" }, null, { Unrelated: 1 }]) {
            const harness = await startFlightHarness({ responses: { [SIZE]: response } });

            assert.deepEqual(harness.errors(), []);
            assert.equal(harness.element("flightLogStorageBytes").textContent, "-- / -- bytes");
        }
    });

    it("stays quiet on open when there is no backend API", async () => {
        const harness = await startFlightHarness({ backend: null });

        assert.deepEqual(harness.errors(), []);
        assert.equal(harness.element("flightLogStoragePercent").textContent, "--%");
    });
});

describe("Flight Logs - requesting", () => {
    const storage = { [SIZE]: storageResponse(1024) };

    it("adds statistics after the logs and leaves them out of the saved file", async () => {
        const { backend } = flightBackend();
        const harness = await startFlightHarness({ responses: storage, backend });

        await harness.click("requestFlightLogs");

        const stats = statRows(harness);
        assert.equal(stats[0].text, "----- Statistics -----");
        assert.match(stats[1].text, /^Total 3 \| Info 1 \| Warnings 1 \| Errors 1 \| Packets 2 \| Retrieval time /);
        assert.equal(stats[1].severity, "error");
        assert.ok(stats.some(r => r.text === "USBC: 2 entries | 1 warnings | 0 errors"));
        assert.ok(stats.some(r => r.tag === "ERRORS" && r.text === "ESC: Bad CRC x1"));
        assert.ok(stats.some(r => r.tag === "WARNINGS" && r.text === "USBC: Invalid CRC (COM1) x1"));

        await harness.click("saveFlightLogs");
        const [, file] = harness.calls.find(([name]) => name === "saveLogFile");
        assert.equal(file.content.trim().split("\n").length, 3);
    });

    it("does not count peripheral entries in the statistics", async () => {
        const { backend } = flightBackend({ packets: [packetOf(recordHex(0, 5, 0, 1, 1000), REC_INFO)] });
        const harness = await startFlightHarness({ responses: storage, backend });

        await harness.click("requestFlightLogs");

        const stats = statRows(harness);
        assert.match(stats[1].text, /^Total 1 \| /);
        assert.ok(stats.some(r => r.text === "Peripheral entries (not counted above): 1"));
        assert.equal(flightRows(harness).length, 2);   /* still listed as rows */
        assert.ok(stats.some(r => r.text === "No errors recorded."));
    });

    it("shows no statistics when the drone has no logs", async () => {
        const { backend } = flightBackend({ packets: [] });
        const harness = await startFlightHarness({ responses: storage, backend });

        await harness.click("requestFlightLogs");

        assert.equal(statRows(harness).length, 0);
    });
    it("explains that the commands are not hooked up yet", async () => {
        const harness = await startFlightHarness({ ready: false });

        await harness.click("requestFlightLogs");

        assert.equal(harness.errors().length, 1);
        assert.match(harness.errors()[0], /^Flight log commands are not hooked up yet\./);
        assert.deepEqual(harness.commands(), []);
        for (const id of FLIGHT_BUTTONS) assert.equal(harness.element(id).disabled, false);
    });

    it("lists the streamed logs in order, starts the dump, and refreshes the storage", async () => {
        const { backend, state } = flightBackend();
        const harness = await startFlightHarness({ responses: storage, backend });

        await harness.click("requestFlightLogs");

        assert.deepEqual(plainRows(harness), EXPECTED_FLIGHT_ROWS);
        assert.deepEqual(state.dumps, [harness.hooks.FLIGHT_LOG_CONFIG.startCommand]);
        assert.equal(state.offCalls, 1, "the packet listener is removed afterwards");
        assert.deepEqual(harness.commands(), [SIZE, SIZE]);   /* once on open, once after the dump */
        assert.equal(harness.element("flightLogList").querySelector(".log-empty"), null);
        assert.deepEqual(harness.errors(), []);
    });

    it("shows rows as packets arrive, before the dump has finished", async () => {
        let release;
        const gate = new Promise(resolve => { release = resolve; });
        const { backend } = flightBackend({
            dump: async state => {
                state.listener(FLIGHT_PACKETS[0]);
                await gate;
                state.listener(FLIGHT_PACKETS[1]);
                return OK_RESULT;
            }
        });
        const harness = await startFlightHarness({ responses: storage, backend });

        const pending = harness.click("requestFlightLogs");
        await harness.flush();
        assert.deepEqual(plainRows(harness), EXPECTED_FLIGHT_ROWS.slice(0, 2));

        release();
        await pending;
        assert.deepEqual(plainRows(harness), EXPECTED_FLIGHT_ROWS);
    });

    it("clears the previous list before a new request", async () => {
        const { backend } = flightBackend();
        const harness = await startFlightHarness({ responses: storage, backend });
        await harness.click("requestFlightLogs");

        await harness.click("requestFlightLogs");

        assert.equal(flightRows(harness).length, 3);
    });

    it("decodes unknown level, subsystem and event codes without failing", async () => {
        const { backend } = flightBackend({ packets: [packetOf(recordHex(9, 99, 5, 1, 1000))] });
        const harness = await startFlightHarness({ responses: storage, backend });

        await harness.click("requestFlightLogs");

        assert.deepEqual(plainRows(harness), [
            { time: "1.000s", source: "FW", tag: "INFO", text: "SUBSYS 99: event 5 (value 1)" }
        ]);
    });

    it("is not affected by the Debug Log filters", async () => {
        const { backend } = flightBackend();
        const harness = await startFlightHarness({ responses: storage, backend });
        await harness.setFilter("source", "FW", false);
        await harness.setFilter("source", "SW", false);

        await harness.click("requestFlightLogs");

        assert.equal(flightRows(harness).length, 3);
        assert.ok(flightRows(harness).every(row => !row.hidden));
    });

    it("renders each entry as four plain-text spans", async () => {
        const { backend } = flightBackend();
        const harness = await startFlightHarness({ responses: storage, backend });

        await harness.click("requestFlightLogs");

        for (const { row } of flightRows(harness)) {
            assert.equal(row.children.length, 4);
            assert.equal(row.innerHTMLWrites.length, 0);
            row.children.forEach(span => assert.equal(span.children.length, 0));
        }
    });

    it("shows a message when the drone has no stored logs", async () => {
        const { backend } = flightBackend({ packets: [], result: { count: 0, status: 0, error: null } });
        const harness = await startFlightHarness({ responses: storage, backend });

        await harness.click("requestFlightLogs");

        const [empty] = harness.element("flightLogList").children;
        assert.equal(empty.classList.contains("log-empty"), true);
        assert.equal(empty.textContent, "The drone has no stored flight logs.");
        assert.equal(flightRows(harness).length, 0);
        assert.deepEqual(harness.errors(), []);
    });

    it("ignores packets that carry no log data", async () => {
        const { backend } = flightBackend({ packets: [{ name: "Flight Log Dump" }, { log: {} }, null] });
        const harness = await startFlightHarness({ responses: storage, backend });

        await harness.click("requestFlightLogs");

        assert.equal(flightRows(harness).length, 0);
        assert.equal(harness.element("flightLogList").children[0].textContent, "The drone has no stored flight logs.");
    });

    it("keeps only the newest entries when the drone sends more than the maximum", async () => {
        const max = createHarness().hooks.MAX_LOG_ENTRIES;
        const records = Array.from({ length: max + 2 }, (_, i) => recordHex(0, 4, 0, 1, i * 1000));
        const { backend } = flightBackend({ packets: [packetOf(...records)] });
        const harness = await startFlightHarness({ responses: storage, backend });

        await harness.click("requestFlightLogs");

        const rows = flightRows(harness);
        assert.equal(rows.length, max);
        assert.equal(rows[0].time, "2.000s");
        assert.equal(rows[max - 1].time, `${max + 1}.000s`);
    });

    it("shows an error when the dump fails before any entry arrives", async () => {
        const { backend, state } = flightBackend({
            packets: [],
            result: { count: 0, status: 0, error: "EEPROM read failed" }
        });
        const harness = await startFlightHarness({ responses: storage, backend });

        await harness.click("requestFlightLogs");

        assert.deepEqual(harness.errors(), ["EEPROM read failed"]);
        assert.equal(state.offCalls, 1);
        for (const id of FLIGHT_BUTTONS) assert.equal(harness.element(id).disabled, false);
    });

    it("keeps the entries received so far when the dump fails part way", async () => {
        const { backend } = flightBackend({
            packets: [FLIGHT_PACKETS[0]],
            result: { count: 2, status: 0, error: "The drone stopped sending flight logs before the dump finished." }
        });
        const harness = await startFlightHarness({ responses: storage, backend });

        await harness.click("requestFlightLogs");

        assert.deepEqual(harness.errors(), [
            "The drone stopped sending flight logs before the dump finished. Showing the 2 entries received so far."
        ]);
        assert.equal(flightRows(harness).length, 2);
    });

    it("reports a negative status from the drone", async () => {
        const { backend } = flightBackend({ result: { count: 3, status: -2, error: null } });
        const harness = await startFlightHarness({ responses: storage, backend });

        await harness.click("requestFlightLogs");

        assert.deepEqual(harness.errors(), [
            "The drone reported an error while reading flight logs (status -2). The list may be incomplete."
        ]);
        assert.equal(flightRows(harness).length, 3);
    });

    it("shows an error when the storage reply after the logs has no valid numbers", async () => {
        let size = storageResponse(1024);
        const { backend } = flightBackend();
        const harness = await startFlightHarness({ responses: { [SIZE]: () => size }, backend });
        size = { "Current Usage (in bytes)": "abc", "Total (in bytes)": 4096 };

        await harness.click("requestFlightLogs");

        assert.deepEqual(harness.errors(), ["The storage response did not include valid used and total values."]);
        assert.equal(harness.element("flightLogStorageBytes").textContent, "1,024 / 4,096 bytes");
        assert.equal(flightRows(harness).length, 3);
    });

    it("shows an error when a request is attempted without a backend API", async () => {
        const harness = await startFlightHarness({ backend: null });

        await harness.click("requestFlightLogs");

        assert.deepEqual(harness.errors(), ["Backend API not available."]);
    });

    it("shows an error when the backend has no streaming functions", async () => {
        const harness = await startFlightHarness({ responses: storage });

        await harness.click("requestFlightLogs");

        assert.deepEqual(harness.errors(), ["Backend API not available."]);
    });

    it("locks the buttons and ignores repeat clicks while a request is running", async () => {
        let release;
        const gate = new Promise(resolve => { release = resolve; });
        const { backend, state } = flightBackend({
            dump: async s => { FLIGHT_PACKETS.forEach(p => s.listener(p)); await gate; return OK_RESULT; }
        });
        const harness = await startFlightHarness({ responses: storage, backend });

        const first = harness.click("requestFlightLogs");
        await harness.flush();
        for (const id of FLIGHT_BUTTONS) assert.equal(harness.element(id).disabled, true, id);

        await harness.click("requestFlightLogs");
        await harness.click("clearFlightLogs");
        assert.equal(state.dumps.length, 1);
        assert.equal(harness.clearDialog.shownCount, 0);

        release();
        await first;
        for (const id of FLIGHT_BUTTONS) assert.equal(harness.element(id).disabled, false, id);
        assert.equal(flightRows(harness).length, 3);
    });
});

describe("Flight Logs - saving", () => {
    const storage = { [SIZE]: storageResponse(1024) };

    it("shows an error and does not save when no logs have been requested", async () => {
        const harness = await startFlightHarness({ responses: storage });

        await harness.click("saveFlightLogs");

        assert.deepEqual(harness.errors(), ["There are no flight logs to save. Request them from the drone first."]);
        assert.equal(harness.calls.some(([name]) => name === "saveLogFile"), false);
    });

    it("saves the listed logs in the Debug Log line format", async () => {
        const harness = await startFlightHarness({ responses: storage, backend: flightBackend().backend });
        await harness.click("requestFlightLogs");

        await harness.click("saveFlightLogs");

        const [, file] = harness.calls.find(([name]) => name === "saveLogFile");
        assert.equal(
            file.content,
            "[5.000s] [FW] [ERROR  ] ESC: Bad CRC (value 7)\n" +
            "[9.000s] [FW] [WARNING] USBC: Invalid CRC (COM1) (value 2)\n" +
            "[53.451s] [FW] [INFO   ] USBC: Connection (value 1)\n"
        );
        assert.match(file.defaultFileName, /^oscar-flight-log-.*\.txt$/);
        assert.deepEqual(harness.errors(), []);
    });

    it("does not save the empty-list message as a log", async () => {
        const { backend } = flightBackend({ packets: [] });
        const harness = await startFlightHarness({ responses: storage, backend });
        await harness.click("requestFlightLogs");

        await harness.click("saveFlightLogs");

        assert.deepEqual(harness.errors(), ["There are no flight logs to save. Request them from the drone first."]);
    });

    it("stays quiet when the save dialog is canceled", async () => {
        const harness = await startFlightHarness({
            responses: storage,
            backend: { ...flightBackend().backend, saveLogFile: async () => ({ canceled: true }) }
        });
        await harness.click("requestFlightLogs");

        await harness.click("saveFlightLogs");

        assert.deepEqual(harness.errors(), []);
    });

    it("reports a failure to write the file", async () => {
        const harness = await startFlightHarness({
            responses: storage,
            backend: { ...flightBackend().backend, saveLogFile: async () => { throw new Error("Disk full"); } }
        });
        await harness.click("requestFlightLogs");

        await harness.click("saveFlightLogs");

        assert.deepEqual(harness.errors(), ["Disk full"]);
    });
});

describe("Flight Logs - clearing", () => {
    /* A drone whose usage only drops after `dropAfterPolls` size reads following the clear.
     * An empty log area reads 48 (FLIGHT_LOG_START_ADDR), not 0. */
    function erasingDrone({ start = 1024, dropAfterPolls = 0, clear } = {}) {
        const drone = { cleared: false, polls: 0, sizeReads: 0 };
        drone.responses = {
            [SIZE]: () => {
                drone.sizeReads++;
                if (drone.cleared) drone.polls++;
                const erased = drone.cleared && drone.polls >= dropAfterPolls;
                return storageResponse(erased ? 48 : start);
            },
            ClearFlightLogs: clear ?? (() => { drone.cleared = true; return { Cleared: "Done" }; })
        };
        return drone;
    }

    /* Records every sleep and what the storage readout said at that moment */
    function watchSleeps(harness) {
        const watch = { count: 0, readouts: [] };
        harness.hooks.flDeps.sleep = async () => {
            watch.count++;
            watch.readouts.push(harness.element("flightLogStorageBytes").textContent);
        };
        return watch;
    }

    it("explains that the commands are not hooked up before showing the warning", async () => {
        const harness = await startFlightHarness({ ready: false });

        await harness.click("clearFlightLogs");

        assert.equal(harness.errors().length, 1);
        assert.match(harness.errors()[0], /not hooked up yet/);
        assert.equal(harness.clearDialog.shownCount, 0);
    });

    it("warns with the amount of stored data and erases nothing when canceled", async () => {
        const drone = erasingDrone();
        const harness = await startFlightHarness({
            responses: drone.responses, backend: flightBackend().backend, dialogChoice: "cancel"
        });
        await harness.click("requestFlightLogs");

        await harness.click("clearFlightLogs");

        assert.equal(harness.clearDialog.shownCount, 1);
        assert.equal(
            harness.element("clearFlightLogsSummary").textContent,
            "About 1,024 bytes of stored log data will be erased from the drone's EEPROM. " +
            "Save the logs to a file first if you want to keep them."
        );
        assert.equal(harness.commands().includes("ClearFlightLogs"), false);
        assert.equal(flightRows(harness).length, 3);
    });

    it("uses a general warning when the stored amount is unknown", async () => {
        const harness = await startFlightHarness({
            responses: { [SIZE]: { ERROR: "offline" } },
            dialogChoice: "cancel"
        });

        await harness.click("clearFlightLogs");

        assert.equal(
            harness.element("clearFlightLogsSummary").textContent,
            "All log data stored on the drone's EEPROM will be erased. Save the logs to a file first if you want to keep them."
        );
    });

    it("erases the logs after confirmation, empties the list, and shows the new usage", async () => {
        const drone = erasingDrone();
        const harness = await startFlightHarness({ responses: drone.responses, backend: flightBackend().backend });
        await harness.click("requestFlightLogs");

        await harness.click("clearFlightLogs");

        assert.ok(harness.calls.some(call => call[0] === "updateValue" && call[1] === "ClearFlightLogs" && call[2] === ""));
        assert.equal(flightRows(harness).length, 0);
        assert.equal(harness.element("flightLogList").children[0].textContent, "The drone has no stored flight logs.");
        assert.equal(harness.element("flightLogStorageBytes").textContent, "48 / 4,096 bytes");
        assert.equal(harness.element("flightLogStoragePercent").textContent, "1.2%");
        assert.equal(harness.hooks.flState.clearing, false);
        assert.deepEqual(harness.errors(), []);
        for (const id of FLIGHT_BUTTONS) assert.equal(harness.element(id).disabled, false);
    });

    it("shows Clearing… and keeps polling until the usage drops", async () => {
        const drone = erasingDrone({ dropAfterPolls: 3 });
        const harness = await startFlightHarness({ responses: drone.responses });
        const watch = watchSleeps(harness);

        await harness.click("clearFlightLogs");

        assert.equal(drone.polls, 3);
        assert.equal(watch.count, 3);
        assert.deepEqual(watch.readouts, ["Clearing…", "Clearing…", "Clearing…"]);
        assert.equal(harness.element("flightLogStorageBytes").textContent, "48 / 4,096 bytes");
        assert.equal(harness.hooks.flState.clearing, false);
    });

    it("stops waiting after the maximum number of polls if the usage never drops", async () => {
        const drone = erasingDrone({ dropAfterPolls: Infinity });
        const harness = await startFlightHarness({ responses: drone.responses });
        const watch = watchSleeps(harness);

        await harness.click("clearFlightLogs");

        assert.equal(watch.count, harness.hooks.FL_CLEAR_MAX_POLLS);
        assert.equal(harness.hooks.flState.clearing, false);
        assert.equal(harness.element("flightLogStorageBytes").textContent, "1,024 / 4,096 bytes");
        for (const id of FLIGHT_BUTTONS) assert.equal(harness.element(id).disabled, false);
    });

    it("keeps polling through failed size reads while the drone is busy", async () => {
        let reads = 0;
        let cleared = false;
        const harness = await startFlightHarness({
            responses: {
                [SIZE]: () => {
                    if (!cleared) return storageResponse(1024);
                    reads++;
                    return reads < 3 ? { ERROR: "busy" } : storageResponse(48);
                },
                ClearFlightLogs: () => { cleared = true; return { Cleared: "Done" }; }
            }
        });
        const watch = watchSleeps(harness);

        await harness.click("clearFlightLogs");

        assert.equal(watch.count, 3);
        assert.equal(harness.element("flightLogStorageBytes").textContent, "48 / 4,096 bytes");
        assert.deepEqual(harness.errors(), []);
    });

    it("does not poll when the log area was already empty", async () => {
        const drone = erasingDrone({ start: 48 });
        const harness = await startFlightHarness({ responses: drone.responses });
        const watch = watchSleeps(harness);

        await harness.click("clearFlightLogs");

        assert.equal(watch.count, 0);
        assert.equal(harness.hooks.flState.clearing, false);
        assert.equal(harness.element("flightLogStorageBytes").textContent, "48 / 4,096 bytes");
        assert.deepEqual(harness.errors(), []);
    });

    it("does not poll when the starting usage is unknown", async () => {
        const harness = await startFlightHarness({
            responses: { [SIZE]: { ERROR: "offline" }, ClearFlightLogs: { Cleared: "Done" } }
        });
        const watch = watchSleeps(harness);

        await harness.click("clearFlightLogs");

        assert.equal(watch.count, 0);
        assert.deepEqual(harness.errors(), []);
    });

    it("keeps the logs and shows the error when the drone refuses to clear", async () => {
        const drone = erasingDrone({ clear: { ERROR: "write protected" } });
        const harness = await startFlightHarness({ responses: drone.responses, backend: flightBackend().backend });
        await harness.click("requestFlightLogs");

        await harness.click("clearFlightLogs");

        assert.deepEqual(harness.errors(), ["ClearFlightLogs failed: write protected"]);
        assert.equal(flightRows(harness).length, 3);
        assert.equal(harness.hooks.flState.clearing, false);
    });

    it("shows an error after confirmation when there is no backend API", async () => {
        const harness = await startFlightHarness({ backend: null });

        await harness.click("clearFlightLogs");

        assert.equal(harness.clearDialog.shownCount, 1);
        assert.deepEqual(harness.errors(), ["Backend API not available."]);
    });
});
describe("Flight Logs - extra coverage", () => {
    it("skips the storage read when no storage command is configured", async () => {
        const { backend } = flightBackend();
        const harness = createHarness({ backend });
        harness.hooks.FLIGHT_LOG_CONFIG.ready = true;
        harness.hooks.FLIGHT_LOG_CONFIG.storageCommand = "";
        await harness.start();
        assert.deepEqual(harness.commands(), []);

        await harness.click("requestFlightLogs");

        assert.equal(flightRows(harness).length, 3);
        assert.deepEqual(harness.commands(), []);
        assert.deepEqual(harness.errors(), []);
    });

    it("ignores a trailing partial record in a packet", async () => {
        const { backend } = flightBackend({
            packets: [{ log: { data: REC_INFO + "0004" } }]
        });
        const harness = await startFlightHarness({
            responses: { [SIZE]: storageResponse(1024) }, backend
        });

        await harness.click("requestFlightLogs");

        assert.deepEqual(plainRows(harness), [EXPECTED_FLIGHT_ROWS[2]]);
    });

    it("reads timestamps with the top bit set as unsigned", async () => {
        const { backend } = flightBackend({
            packets: [packetOf(recordHex(0, 4, 0, 1, 0x80000000))]
        });
        const harness = await startFlightHarness({
            responses: { [SIZE]: storageResponse(1024) }, backend
        });

        await harness.click("requestFlightLogs");

        assert.equal(flightRows(harness)[0].time, "2147483.648s");
    });
});
describe("Flight Logs - direct rendering", () => {
    it("draws a list of entries, keeps only the newest, and ignores the Debug Log filters", async () => {
        const harness = await startFlightHarness({ ready: false });
        await harness.setFilter("source", "FW", false);
        const max = harness.hooks.MAX_LOG_ENTRIES;
        const entries = Array.from({ length: max + 2 }, (_, i) => (
            { source: "FW", level: "INFO", timestamp: `${i}s`, message: `m${i}` }
        ));

        harness.context.flRenderLogs(entries);

        const rows = flightRows(harness);
        assert.equal(rows.length, max);
        assert.equal(rows[0].text, "m2");
        assert.ok(rows.every(row => !row.hidden));
    });
});
// Firmware tests

const FW_REPLY = {
    Test10: { time: 3, Sensor: "mag", Name: "Late", passed: "pass" },
    Test2: { time: 5, Sensor: "BAR", Name: "Pressure", passed: "fail", Reason: "out of range" },
    Test1: { time: 12, Sensor: "imu", Name: "WhoAmI", passed: "true", Details: { a: 1 } },
    Test3: { Sensor: "MAG", Name: "Self test", passed: "skipped", Reason: "no mag" }
};
const FW_ERROR_ROW = "RunFirmwareTests";
const fwRows = harness => readRows(harness.element("firmwareTestResults"));
const fwRow = (harness, prefix) => fwRows(harness).find(row => row.text.startsWith(prefix));

describe("Firmware tests - results", () => {
    it("lists each result in numeric order with its status, and a statistics summary", async () => {
        const harness = await startHarness({ responses: { RunFirmwareTests: FW_REPLY } });

        await harness.click("runFirmwareTests");

        assert.ok(harness.calls.some(c => c[0] === "updateValue" && c[1] === "RunFirmwareTests" && c[2] === "1"));
        const rows = fwRows(harness);
        assert.equal(rows[0].tag, "DONE");
        assert.equal(rows[0].text, "Firmware reported 4 test result(s).");
        assert.deepEqual(rows.slice(1, 5).map(r => r.text.split(" | ")[0]),
            ["IMU #WhoAmI", "BAR #Pressure", "MAG #Self test", "MAG #Late"]);

        const imu = fwRow(harness, "IMU #WhoAmI");
        assert.equal(imu.tag, "PASS");
        assert.equal(imu.severity, "info");
        assert.equal(imu.text, "IMU #WhoAmI | fw time 12 ms | a=1");

        const bar = fwRow(harness, "BAR #Pressure");
        assert.equal(bar.tag, "FAIL");
        assert.equal(bar.severity, "error");
        assert.match(bar.text, /out of range/);

        const mag = fwRow(harness, "MAG #Self test");
        assert.equal(mag.tag, "SKIP");
        assert.equal(mag.severity, "warning");

        assert.ok(rows.some(r => r.tag === "SUMMARY" && /^Total 4 \| Passed 2 \| Failed 1 \| Skipped 1 \| Run time /.test(r.text)));
        assert.ok(rows.some(r => r.tag === "SUMMARY" && r.text.startsWith("Pass rate: 66.7% (2/3)")));
        assert.ok(rows.some(r => r.tag === "SUMMARY" && r.text === "IMU: 1/1 passed | 0 failed | 0 skipped"));
        assert.ok(rows.some(r => r.tag === "SUMMARY" && r.text === "MAG: 1/1 passed | 0 failed | 1 skipped"));
        assert.ok(rows.some(r => r.tag === "FAILED" && r.text === "BAR #Pressure - out of range"));
        assert.ok(rows.some(r => r.tag === "SKIPPED" && r.text === "MAG #Self test - no mag"));
        assert.equal(rows.some(r => r.text === "No failed tests."), false);
        assert.equal(harness.element("firmwareTestStatus").textContent, "Complete - 2 passed, 1 failed, 1 skipped");
        assert.equal(harness.element("runFirmwareTests").disabled, false);
        assert.equal(harness.element("runFirmwareTests").textContent, "Run Firmware Tests");
        assert.equal(harness.element("firmwareTestResults").querySelector(".log-empty"), null);
    });

    it("says there were no failed tests when everything passes", async () => {
        const harness = await startHarness({
            responses: { RunFirmwareTests: { Test1: { Sensor: "IMU", Name: "A", passed: "ok", time: 1 } } }
        });

        await harness.click("runFirmwareTests");

        assert.ok(fwRows(harness).some(r => r.text === "No failed tests."));
        assert.equal(harness.element("firmwareTestStatus").textContent, "Complete - 1 passed, 0 failed, 0 skipped");
    });

    it("shows an unreadable test entry as a failure", async () => {
        const harness = await startHarness({ responses: { RunFirmwareTests: { Test1: "garbage" } } });

        await harness.click("runFirmwareTests");

        const row = fwRow(harness, "? #Test1");
        assert.equal(row.tag, "FAIL");
        assert.match(row.text, /unreadable test entry/);
    });

    it("fails when the reply holds no test results", async () => {
        const harness = await startHarness({ responses: { RunFirmwareTests: { Unrelated: 1 } } });

        await harness.click("runFirmwareTests");

        const [row] = fwRows(harness);
        assert.equal(row.tag, "FAIL");
        assert.equal(row.text, "The firmware did not return any test results.");
        assert.equal(harness.element("firmwareTestStatus").textContent, "Failed - see the results list");
    });

    it("fails with the firmware's message when the controller returns an error", async () => {
        const harness = await startHarness({ responses: { RunFirmwareTests: { ERROR: "sensor bus busy" } } });

        await harness.click("runFirmwareTests");

        const [row] = fwRows(harness);
        assert.equal(row.tag, "FAIL");
        assert.match(row.text, /sensor bus busy/);
        assert.equal(harness.element("runFirmwareTests").disabled, false);
    });

    it("explains that the tests are not hooked up and sends nothing", async () => {
        const harness = createHarness();
        harness.hooks.FW_TEST_CONFIG.ready = false;
        await harness.start();

        await harness.click("runFirmwareTests");

        assert.equal(harness.errors().length, 1);
        assert.match(harness.errors()[0], /not hooked up yet/);
        assert.deepEqual(harness.commands(), []);
    });

    it("locks the buttons and ignores repeat clicks while the tests run", async () => {
        let release;
        const gate = new Promise(resolve => { release = resolve; });
        const harness = await startHarness({ responses: { RunFirmwareTests: () => gate } });

        const first = harness.click("runFirmwareTests");
        await harness.flush();
        assert.equal(harness.element("runFirmwareTests").disabled, true);
        assert.equal(harness.element("runFirmwareTests").textContent, "Running...");
        assert.equal(harness.element("saveFirmwareTestResults").disabled, true);
        assert.equal(harness.element("firmwareTestStatus").textContent, "Running...");

        await harness.click("runFirmwareTests");
        assert.equal(harness.commands().filter(c => c === "RunFirmwareTests").length, 1);

        release(FW_REPLY);
        await first;
        assert.equal(harness.element("runFirmwareTests").disabled, false);
        assert.equal(harness.element("saveFirmwareTestResults").disabled, false);
    });
});

describe("Firmware tests - two-step firmware", () => {
    async function startTwoStep(responses, config = {}) {
        const harness = createHarness({ responses });
        Object.assign(harness.hooks.FW_TEST_CONFIG, { resultsCommand: "GetFirmwareTestResults", pollMs: 1, ...config });
        await harness.start();
        return harness;
    }

    it("polls the results command until the firmware is done", async () => {
        let polls = 0;
        const harness = await startTwoStep({
            RunFirmwareTests: { Started: "1" },
            GetFirmwareTestResults: () => (++polls < 3 ? { Status: "Running" } : FW_REPLY)
        });

        await harness.click("runFirmwareTests");

        assert.equal(polls, 3);
        assert.equal(harness.commands().filter(c => c === "GetFirmwareTestResults").length, 3);
        assert.equal(fwRows(harness)[0].tag, "DONE");
        assert.equal(harness.element("firmwareTestStatus").textContent, "Complete - 2 passed, 1 failed, 1 skipped");
    });

    it("times out when the firmware never finishes", async () => {
        const harness = await startTwoStep(
            { RunFirmwareTests: { Started: "1" }, GetFirmwareTestResults: { Status: "Running" } },
            { timeoutMs: 5, pollMs: 2 }
        );

        await harness.click("runFirmwareTests");

        const [row] = fwRows(harness);
        assert.equal(row.tag, "FAIL");
        assert.match(row.text, /^Timed out after /);
        assert.equal(harness.element("firmwareTestStatus").textContent, "Failed - see the results list");
    });
});

describe("Firmware tests - filters", () => {
    async function startWithFilters() {
        const harness = createHarness({ responses: { RunFirmwareTests: FW_REPLY } });
        const panel = harness.element("firmwareFilterPanel");
        const boxes = {};
        for (const [kind, value] of [["sensor", "IMU"], ["sensor", "BAR"], ["sensor", "MAG"], ["result", "FAIL"]]) {
            const box = new MockElement("input", { type: "checkbox", dataset: { fwtFilter: kind } });
            box.value = value;
            box.checked = true;
            panel.appendChild(box);
            boxes[value] = box;
        }
        await harness.start();
        await harness.click("runFirmwareTests");
        return { harness, boxes };
    }

    it("hides and shows rows by sensor and by result, and Reset restores them", async () => {
        const { harness, boxes } = await startWithFilters();
        const hidden = () => fwRows(harness).filter(r => r.hidden).map(r => r.text.split(" | ")[0]);
        assert.deepEqual(hidden(), []);

        boxes.IMU.checked = false;
        await boxes.IMU.dispatch("change");
        assert.deepEqual(hidden(), ["IMU #WhoAmI"]);

        boxes.FAIL.checked = false;
        await boxes.FAIL.dispatch("change");
        assert.deepEqual(hidden(), ["IMU #WhoAmI", "BAR #Pressure"]);

        boxes.IMU.checked = true;
        await boxes.IMU.dispatch("change");
        assert.deepEqual(hidden(), ["BAR #Pressure"]);

        await harness.click("firmwareFilterReset");
        assert.deepEqual(hidden(), []);
        assert.ok(Object.values(boxes).every(box => box.checked));
    });

    it("never hides statistics rows", async () => {
        const { harness, boxes } = await startWithFilters();
        for (const box of Object.values(boxes)) {
            box.checked = false;
            await box.dispatch("change");
        }

        const summary = fwRows(harness).filter(r => r.tag === "SUMMARY");
        assert.ok(summary.length > 0);
        assert.ok(summary.every(r => !r.hidden));
    });
});

describe("Firmware tests - saving", () => {
    it("shows an error and downloads nothing before a run", async () => {
        const harness = await startHarness();

        await harness.click("saveFirmwareTestResults");

        assert.deepEqual(harness.errors(), ["Run the firmware tests first - there are no results to save."]);
        assert.deepEqual(harness.downloads, []);
    });

    it("downloads a text report of the last run", async () => {
        const harness = await startHarness({ responses: { RunFirmwareTests: FW_REPLY } });
        await harness.click("runFirmwareTests");

        await harness.click("saveFirmwareTestResults");

        assert.deepEqual(harness.errors(), []);
        assert.equal(harness.downloads.length, 1);
        const [download] = harness.downloads;
        assert.match(download.download, /^oscar-firmware-tests-\d{8}-\d{6}\.txt$/);
        assert.match(download.content, /^OSCAR Firmware Unit Test Report - /);
        assert.match(download.content, /\[PASS\] IMU #WhoAmI \| fw time 12 ms \| a=1/);
        assert.match(download.content, /\[FAIL\] BAR #Pressure/);
        assert.match(download.content, /\[SUMMARY\] Total 4 \| Passed 2/);
    });
});
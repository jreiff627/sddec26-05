const { describe, it } = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

const appRoot = path.join(__dirname, "..");

class MockElement {
    constructor({ tagName = "div", id = "", type = "", dataset = {}, value = "", textContent = "", className = "" } = {}) {
        this.tagName = tagName.toUpperCase();
        this.id = id;
        this.type = type;
        this.dataset = { ...dataset };
        this.value = value;
        this.textContent = String(textContent);
        this.min = "";
        this.max = "";
        this.checked = false;
        this.style = {};
        this.attributes = {};
        this.children = [];
        this.listeners = new Map();
        const classes = new Set(className.split(/\s+/).filter(Boolean));
        this.classList = {
            add: (...names) => names.forEach(name => classes.add(name)),
            remove: (...names) => names.forEach(name => classes.delete(name)),
            contains: name => classes.has(name),
            toggle: (name, force) => {
                const enabled = force === undefined ? !classes.has(name) : force;
                if (enabled) classes.add(name);
                else classes.delete(name);
                return enabled;
            }
        };
        this._innerHTML = "";
    }

    get textContent() { return this._textContent; }
    set textContent(value) { this._textContent = String(value); }
    get innerHTML() { return this._innerHTML; }
    set innerHTML(value) { this._innerHTML = String(value); }

    addEventListener(type, callback) {
        const callbacks = this.listeners.get(type) || [];
        callbacks.push(callback);
        this.listeners.set(type, callbacks);
    }

    async dispatch(type) {
        await Promise.all((this.listeners.get(type) || []).map(callback =>
            callback.call(this, { type, target: this })));
    }

    setAttribute(name, value) { this.attributes[name] = String(value); }

    appendChild(child) {
        this.children.push(child);
        this.textContent += child.textContent;
        return child;
    }
}

function parseAttributes(markup) {
    return Object.fromEntries(
        [...markup.matchAll(/([\w-]+)="([^"]*)"/g)].map(([, key, value]) => [key, value])
    );
}

function toDataset(attributes) {
    return Object.fromEntries(
        Object.entries(attributes)
            .filter(([key]) => key.startsWith("data-"))
            .map(([key, value]) => [
                key.slice(5).replace(/-([a-z])/g, (_, letter) => letter.toUpperCase()),
                value
            ])
    );
}

function createHarness({ response = { ReceiverValues: {} } } = {}) {
    const html = fs.readFileSync(path.join(appRoot, "HTML", "receiver.html"), "utf8")
        .replace(/<!--[\s\S]*?-->/g, "");
    const elements = new Map();

    for (const match of html.matchAll(/<([a-z][\w-]*)\b([^>]*\bid="([^"]+)"[^>]*)>/gi)) {
        const [, tagName, markup, id] = match;
        const attributes = parseAttributes(markup);
        const closeTag = new RegExp(`<${tagName}\\b[^>]*\\bid="${id}"[^>]*>([\\s\\S]*?)<\\/${tagName}>`, "i")
            .exec(html);
        const element = new MockElement({
            tagName,
            id,
            type: attributes.type || "",
            dataset: toDataset(attributes),
            value: attributes.value || "",
            className: attributes.class || "",
            textContent: closeTag ? closeTag[1].replace(/<[^>]*>/g, "").trim() : ""
        });
        element.min = attributes.min || "";
        element.max = attributes.max || "";
        elements.set(id, element);
    }

    const settings = [...html.matchAll(/<([a-z][\w-]*)\b([^>]*\bdata-setting="([^"]+)"[^>]*)>/gi)]
        .map(([, tagName, markup, id]) => {
            const attributes = parseAttributes(markup);
            let element = attributes.id ? elements.get(attributes.id) : null;
            if (!element) {
                element = new MockElement({
                    tagName,
                    id: attributes.id,
                    type: attributes.type || "",
                    dataset: toDataset(attributes),
                    value: attributes.value || "",
                    className: attributes.class || ""
                });
                element.min = attributes.min || "";
                element.max = attributes.max || "";
                if (attributes.id) elements.set(attributes.id, element);
            }
            return element;
        });

    for (let i = 0; i < 4; i++) {
        elements.set(`chVal${i}`, new MockElement({
            tagName: "span",
            id: `chVal${i}`,
            textContent: i === 2 ? "1000" : "1500"
        }));
        elements.set(`chFill${i}`, new MockElement({ tagName: "div", id: `chFill${i}` }));
    }

    const telemetry = [...elements.values()].filter(element => element.dataset.telemetry);
    const listeners = new Map();
    const calls = [];
    const errors = [];
    let streamCallback = null;
    const document = {
        getElementById: id => elements.get(id) || null,
        querySelector(selector) {
            const match = selector.match(/data-telemetry=['"]([^'"]+)/);
            return match ? telemetry.find(element => element.dataset.telemetry === match[1]) || null : null;
        },
        querySelectorAll(selector) {
            if (selector === "[data-setting]") return settings;
            if (selector === "[data-telemetry]") return telemetry;
            return [];
        },
        createElement: tagName => new MockElement({ tagName }),
        createTextNode: text => new MockElement({ textContent: text }),
        addEventListener(type, callback) {
            listeners.set(`document:${type}`, callback);
        }
    };
    const window = {
        backendAPI: {
            async populateAll(command) {
                calls.push(["populateAll", command]);
                return response;
            },
            async updateValue(command, value) {
                calls.push(["updateValue", command, value]);
                return { ok: true };
            },
            onStreamData(callback) {
                calls.push(["onStreamData"]);
                streamCallback = callback;
            },
            offStreamData() {
                calls.push(["offStreamData"]);
                streamCallback = null;
            },
            async startStreaming(command) {
                calls.push(["startStreaming", command]);
                return true;
            },
            async stopStreaming() {
                calls.push(["stopStreaming"]);
                return true;
            }
        },
        addEventListener(type, callback) {
            listeners.set(`window:${type}`, callback);
        }
    };
    const context = {
        window,
        document,
        console: { log() { }, warn() { }, error() { } },
        restoreCachedConfiguration: async () => { },
        seedUncachedSettings: async () => { },
        isConfigurationSettingCached: () => true,
        showError: message => errors.push(message),
        setTimeout,
        clearTimeout,
        Date
    };
    const sourcePath = path.join(appRoot, "Components", "receiver.js");
    const source = fs.readFileSync(sourcePath, "utf8");
    vm.runInNewContext(`${source}
        globalThis.receiverTestHooks = {
            refreshBackendStatus, flattenReceiverData, populateSettings, updateTelemetry,
            updateChannel, updateAttitudeIndicators, channelPercent, updateLinkInfo,
            updateLinkWarnings, clearLinkWarnings, handleReceiverPacket,
            startReceiverStream, stopReceiverStream, resetChannels
        };`, context, { filename: sourcePath });

    return {
        calls,
        context,
        elements,
        errors,
        listeners,
        settings,
        telemetry,
        get streamCallback() { return streamCallback; }
    };
}

const bySetting = (harness, key) =>
    harness.settings.find(element => element.dataset.setting === key);
const byId = (harness, id) => harness.elements.get(id);
const byTelemetry = (harness, key) =>
    harness.telemetry.find(element => element.dataset.telemetry === key);

describe("Receiver page", () => {
    it("loads receiver settings and link status, and reports missing or failed responses", async () => {
        const harness = createHarness({
            response: {
                ReceiverValues: {
                    "Receiver Status": "Connected",
                    "Receiver Protocol": "CRSF",
                    "Serial Receiver Protocol": "ELRS",
                    "Stick Min": -90,
                    "Stick Center": 4,
                    "Stick Max": 95
                }
            }
        });

        await harness.context.receiverTestHooks.refreshBackendStatus();

        assert.ok(harness.calls.some(call =>
            call[0] === "populateAll" && call[1] === "GetReceiverPage"));
        assert.equal(bySetting(harness, "communicationProtocol").textContent, "CRSF");
        assert.equal(bySetting(harness, "serialProtocol").textContent, "ELRS");
        assert.equal(bySetting(harness, "StickMin").value, "-90");
        assert.equal(bySetting(harness, "StickCenter").value, "4");
        assert.equal(bySetting(harness, "StickMax").value, "95");
        assert.equal(byTelemetry(harness, "linkConnected").textContent, "Connected");
        assert.equal(byTelemetry(harness, "linkProtocol").textContent, "CRSF");

        for (const [response, expectedMessage] of [
            [null, undefined],
            [{ ERROR: "Receiver unavailable" }, "Receiver unavailable"]
        ]) {
            const errorHarness = createHarness({ response });
            await errorHarness.context.receiverTestHooks.refreshBackendStatus();
            assert.deepEqual(errorHarness.errors, [expectedMessage]);
        }
    });

    it("flattens receiver protocol, stick, and link fields including the firmware spelling", () => {
        const hooks = createHarness().context.receiverTestHooks;
        assert.deepEqual(
            { ...hooks.flattenReceiverData({ ReceiverValues: {
                "Receiver Status": "Connected",
                "Receiver Protocol": "CRSF",
                "Serial Receiver Protocol": "ELRS",
                "Stick Min": -100,
                "Stick Center": 0,
                "Stick Max": 100
            } }) },
            {
                linkConnected: "Connected",
                communicationProtocol: "CRSF",
                serialProtocol: "ELRS",
                linkProtocol: "CRSF",
                StickMin: -100,
                StickCenter: 0,
                StickMax: 100
            }
        );
        assert.equal(
            hooks.flattenReceiverData({ ReceiverValues: { "Reciever Protocol": "SBUS" } }).linkProtocol,
            "SBUS"
        );
    });

    it("updates channel bars, attitude indicators, and link telemetry from numeric packets", () => {
        const harness = createHarness();
        harness.context.receiverTestHooks.handleReceiverPacket({
            ReceiverData: {
                Roll: 1750,
                Pitch: 1250,
                Throttle: 1800,
                Yaw: 1600,
                "Link Quality": 96,
                RSSI: -72,
                SNR: 24,
                "TX Power": 100
            }
        });

        assert.deepEqual(
            [0, 1, 2, 3].map(index => byId(harness, `chVal${index}`).textContent),
            ["1750", "1250", "1800", "1600"]
        );
        assert.deepEqual(
            [0, 1, 2, 3].map(index => byId(harness, `chFill${index}`).style.width),
            ["75%", "25%", "80%", "60%"]
        );
        assert.equal(byId(harness, "rollLine").attributes.transform, "rotate(22.5)");
        assert.equal(byId(harness, "attRoll").textContent, "23°");
        assert.equal(byId(harness, "attPitch").textContent, "-23°");
        assert.equal(byId(harness, "attYaw").textContent, "9°");
        assert.equal(byTelemetry(harness, "linkQuality").textContent, "96");
        assert.equal(byTelemetry(harness, "linkRSSI").textContent, "-72");
        assert.equal(byTelemetry(harness, "linkSNR").textContent, "24");
        assert.equal(byTelemetry(harness, "linkTXPower").textContent, "100");
    });

    it("clamps channel fill and attitude deflection at their limits", () => {
        const harness = createHarness();
        harness.context.receiverTestHooks.handleReceiverPacket({
            ReceiverData: {
                Roll: 2500,
                Pitch: 500,
                Throttle: 500,
                Yaw: 2500
            }
        });

        assert.deepEqual(
            [0, 1, 2, 3].map(index => byId(harness, `chFill${index}`).style.width),
            ["100%", "0%", "0%", "100%"]
        );
        assert.deepEqual(
            ["rollLine", "pitchLine", "yawArrow"].map(id => byId(harness, id).attributes.transform),
            ["rotate(45)", "rotate(-45)", "rotate(45)"]
        );
        assert.deepEqual(
            ["attRoll", "attPitch", "attYaw"].map(id => byId(harness, id).textContent),
            ["45°", "-45°", "45°"]
        );
        assert.equal(harness.context.receiverTestHooks.channelPercent(0, 0), 0);
        assert.equal(harness.context.receiverTestHooks.channelPercent(0, 3000), 100);
    });

    it("reflects connected and disconnected link states", () => {
        const harness = createHarness();
        const hooks = harness.context.receiverTestHooks;
        const status = byId(harness, "statusConnected");

        hooks.updateTelemetry({ linkConnected: true });
        assert.equal(status.textContent, "Connected");
        assert.equal(status.classList.contains("connected"), true);

        hooks.updateTelemetry({ linkConnected: "0" });
        assert.equal(status.textContent, "Disconnected");
        assert.equal(status.classList.contains("connected"), false);
    });

    it("shows caution and critical link warnings at the configured boundaries, then clears them", () => {
        const harness = createHarness();
        const hooks = harness.context.receiverTestHooks;
        const cases = [
            ["warnRSSI", 85, -95, 25, -101],
            ["warnSNR", 85, -70, 18, 14],
            ["warnLQ", 85, -70, 25, 79]
        ];

        for (const [id, lq, rssi, snr, criticalValue] of cases) {
            const warning = byId(harness, id);
            hooks.updateLinkWarnings(lq, rssi, snr);
            assert.equal(warning.classList.contains("active"), true);
            assert.equal(warning.classList.contains("caution"), true);

            if (id === "warnRSSI") hooks.updateLinkWarnings(lq, -100, snr);
            if (id === "warnSNR") hooks.updateLinkWarnings(lq, rssi, 15);
            if (id === "warnLQ") hooks.updateLinkWarnings(80, rssi, snr);
            assert.equal(warning.classList.contains("caution"), true);
            assert.equal(warning.classList.contains("critical"), false);

            if (id === "warnRSSI") hooks.updateLinkWarnings(lq, criticalValue, snr);
            if (id === "warnSNR") hooks.updateLinkWarnings(lq, rssi, criticalValue);
            if (id === "warnLQ") hooks.updateLinkWarnings(criticalValue, rssi, snr);
            assert.equal(warning.classList.contains("critical"), true, id);

            if (id === "warnRSSI") hooks.updateLinkWarnings(85, -90, 25);
            if (id === "warnSNR") hooks.updateLinkWarnings(85, -70, 20);
            if (id === "warnLQ") hooks.updateLinkWarnings(90, -70, 25);
            assert.equal(warning.classList.contains("active"), false);
        }
    });

    it("treats all-zero link readings as no data and suppresses warnings", () => {
        const harness = createHarness();
        const hooks = harness.context.receiverTestHooks;
        hooks.updateLinkWarnings(50, -120, 1);
        hooks.updateLinkWarnings(0, 0, 0);

        for (const id of ["warnRSSI", "warnSNR", "warnLQ"]) {
            assert.equal(byId(harness, id).classList.contains("active"), false);
        }
    });

    it("ignores empty and malformed stream packets without throwing", () => {
        const harness = createHarness();
        const hooks = harness.context.receiverTestHooks;
        for (const packet of [null, undefined, {}, { ReceiverData: null }, { ReceiverData: "bad" }]) {
            assert.doesNotThrow(() => hooks.handleReceiverPacket(packet));
        }
        assert.equal(byId(harness, "chVal0").textContent, "1500");
    });

    it("starts the receiver stream and cleans up listeners, displays, and warnings on pagehide", async () => {
        const harness = createHarness({
            response: { ReceiverValues: { "Receiver Status": "Connected" } }
        });
        await harness.listeners.get("document:DOMContentLoaded")();
        assert.deepEqual(
            harness.calls.filter(call => ["onStreamData", "startStreaming"].includes(call[0])),
            [["onStreamData"], ["startStreaming", "StartReceiverStreamData"]]
        );
        assert.equal(typeof harness.streamCallback, "function");

        harness.streamCallback({ ReceiverData: {
            Roll: 1900, Pitch: 1200, Throttle: 1700, Yaw: 1800,
            "Link Quality": 70, RSSI: -110, SNR: 10, "TX Power": 50
        } });
        await harness.listeners.get("window:pagehide")();

        assert.deepEqual(
            harness.calls.filter(call => ["offStreamData", "stopStreaming"].includes(call[0])),
            [["offStreamData"], ["stopStreaming"]]
        );
        assert.equal(harness.streamCallback, null);
        assert.deepEqual(
            [0, 1, 2, 3].map(index => byId(harness, `chVal${index}`).textContent),
            ["1500", "1500", "1000", "1500"]
        );
        assert.deepEqual(
            [0, 1, 2, 3].map(index => byId(harness, `chFill${index}`).style.width),
            ["50%", "50%", "0%", "50%"]
        );
        assert.deepEqual(
            ["attRoll", "attPitch", "attYaw"].map(id => byId(harness, id).textContent),
            ["0°", "0°", "0°"]
        );
        for (const id of ["warnRSSI", "warnSNR", "warnLQ"]) {
            assert.equal(byId(harness, id).classList.contains("active"), false);
        }
    });
});

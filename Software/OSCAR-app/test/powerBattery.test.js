const { describe, it } = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

const appRoot = path.join(__dirname, "..");

class MockElement {
    constructor({ tagName = "span", id = "", dataset = {}, value = "", textContent = "--", type = "" } = {}) {
        this.tagName = tagName.toUpperCase();
        this.id = id;
        this.dataset = { ...dataset };
        this.value = value;
        this.textContent = textContent;
        this.type = type;
        this.min = "";
        this.max = "";
        this.step = "";
        this.options = [];
        this.listeners = new Map();
    }

    get selectedIndex() {
        return this.options.findIndex(option => option.value === this.value);
    }

    addEventListener(type, callback) {
        const callbacks = this.listeners.get(type) || [];
        callbacks.push(callback);
        this.listeners.set(type, callbacks);
    }

    dispatch(type) {
        for (const callback of this.listeners.get(type) || []) {
            callback({ type, target: this });
        }
    }
}

function createPageElements() {
    const html = fs.readFileSync(path.join(appRoot, "HTML", "powerBattery.html"), "utf8")
        .replace(/<!--[\s\S]*?-->/g, "");
    const settings = [...html.matchAll(/<input\b([^>]*)>/gi)].map(([, markup]) => {
        const attributes = Object.fromEntries(
            [...markup.matchAll(/([\w-]+)="([^"]*)"/g)].map(([, key, value]) => [key, value])
        );
        const dataset = Object.fromEntries(
            Object.entries(attributes)
                .filter(([key]) => key.startsWith("data-"))
                .map(([key, value]) => [
                    key.slice(5).replace(/-([a-z])/g, (_, letter) => letter.toUpperCase()),
                    value
                ])
        );
        return new MockElement({
            tagName: "input",
            id: attributes.id,
            dataset,
            type: attributes.type,
            value: attributes.value || ""
        });
    });
    settings.forEach((element, index) => {
        const markup = [...html.matchAll(/<input\b([^>]*)>/gi)][index][1];
        const attributes = Object.fromEntries(
            [...markup.matchAll(/([\w-]+)="([^"]*)"/g)].map(([, key, value]) => [key, value])
        );
        element.min = attributes.min || "";
        element.max = attributes.max || "";
        element.step = attributes.step || "";
    });

    const telemetry = [...html.matchAll(/<[^>]+\bdata-telemetry="([^"]+)"[^>]*>([\s\S]*?)<\/[^>]+>/gi)]
        .map(([, key, content]) => new MockElement({
            dataset: { telemetry: key },
            textContent: content.replace(/<[^>]*>/g, "").trim() || "--"
        }));
    return { settings, telemetry };
}

function createHarness({ response = { VoltagePageValues: {} }, cached = {} } = {}) {
    const { settings, telemetry } = createPageElements();
    const listeners = new Map();
    const calls = [];
    const errors = [];
    const document = {
        querySelectorAll(selector) {
            if (selector === "[data-setting]") return settings;
            if (selector === "[data-telemetry]") return telemetry;
            return [];
        },
        addEventListener(type, callback) {
            listeners.set(`document:${type}`, callback);
        }
    };
    const window = {
        backendAPI: {
            async getCachedConfiguration() {
                calls.push(["getCachedConfiguration"]);
                return cached;
            },
            async populateAll(command) {
                calls.push(["populateAll", command]);
                return response;
            },
            async updateValue(key, value) {
                calls.push(["updateValue", key, value]);
                return { ok: true };
            }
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
        clearTimeout
    };
    const sourcePath = path.join(appRoot, "Components", "powerBattery.js");
    const source = fs.readFileSync(sourcePath, "utf8");
    vm.runInNewContext(`${source}
        globalThis.powerBatteryTestHooks = {
            refreshBackendStatus, populateSettings, updateTelemetry, sendUpdate,
            attachUpdateListeners, computePackTelemetry
        };`, context, { filename: sourcePath });

    return { calls, context, errors, listeners, settings, telemetry };
}

const bySetting = (harness, key) =>
    harness.settings.find(element => element.dataset.setting === key);
const byTelemetry = (harness, key) =>
    harness.telemetry.find(element => element.dataset.telemetry === key);

describe("Power and Battery page", () => {
    it("fetches initial values and populates the active battery settings", async () => {
        const harness = createHarness({
            response: {
                VoltagePageValues: {
                    MinCellVoltage1: 3300,
                    WarningCellVoltage1: 3600,
                    BatteryCapacity1: 12000
                }
            }
        });

        await harness.context.powerBatteryTestHooks.refreshBackendStatus();

        assert.ok(harness.calls.some(call =>
            call[0] === "populateAll" && call[1] === "GetInitialValuesVolt"));
        assert.equal(bySetting(harness, "MinCellVoltage").value, "3.3");
        assert.equal(bySetting(harness, "WarningCellVoltage").value, "3.6");
        assert.equal(bySetting(harness, "BatteryCapacity").value, "12000");
    });

    it("shows an error for missing, failed, malformed, or unexpected backend responses", async () => {
        const responses = [
            [null, undefined],
            [{ ERROR: "Power data unavailable" }, "Power data unavailable"],
            ['{"VoltagePageValues":', "Backend returned invalid JSON"],
            [{}, "Unexpected response from backend"]
        ];

        for (const [response, expectedMessage] of responses) {
            const harness = createHarness({ response });
            await harness.context.powerBatteryTestHooks.refreshBackendStatus();
            assert.deepEqual(harness.errors, [expectedMessage]);
        }
    });

    it("maps voltage and current source text to matching dropdown values", () => {
        const harness = createHarness();
        const voltageSource = new MockElement({
            tagName: "select",
            dataset: { setting: "VoltMeterSource" }
        });
        const currentSource = new MockElement({
            tagName: "select",
            dataset: { setting: "CurrentMeterSource" }
        });
        for (const select of [voltageSource, currentSource]) {
            select.options = [
                { text: "ESC Telemetry", value: "esc" },
                { text: "Onboard ADC", value: "adc" }
            ];
        }
        harness.settings.push(voltageSource, currentSource);
        harness.context.powerBatteryTestHooks.populateSettings({
            VoltMeterSource: "Onboard ADC",
            CurrentMeterSource: "ESC Telemetry"
        });
        assert.equal(voltageSource.value, "adc");
        assert.equal(currentSource.value, "esc");
    });

    it("aggregates connected batteries and displays the pack telemetry", () => {
        const harness = createHarness();
        harness.context.powerBatteryTestHooks.updateTelemetry({
            Connected1: true,
            Connected2: "False",
            Connected3: "True",
            Connected4: false,
            BatteryVolt1: 12.4,
            BatteryVolt2: 99,
            BatteryVolt3: 12.8,
            BatteryVolt4: 99,
            mAhUsed1: 100.4,
            mAhUsed2: 200.4,
            mAhUsed3: 300.4,
            mAhUsed4: 400.4,
            CurrentDraw1: 10,
            CurrentDraw2: 20,
            CurrentDraw3: 30,
            CurrentDraw4: 40
        });

        assert.equal(byTelemetry(harness, "PackConnected").textContent, "2 / 4");
        assert.equal(byTelemetry(harness, "PackAvgVoltage").textContent, "12.60");
        assert.equal(byTelemetry(harness, "PackmAhUsed").textContent, "1001.60");
        assert.equal(byTelemetry(harness, "PackCurrentDraw").textContent, "100.00");
    });

    it("handles all supported true values and zero connected batteries", () => {
        const harness = createHarness();
        const hooks = harness.context.powerBatteryTestHooks;

        assert.deepEqual(
            { ...hooks.computePackTelemetry({
                Connected1: "True",
                Connected2: "true",
                Connected3: true,
                Connected4: "True",
                BatteryVolt1: 11,
                BatteryVolt2: 12,
                BatteryVolt3: 13,
                BatteryVolt4: 14
            }) },
            {
                PackConnected: "4 / 4",
                PackAvgVoltage: "12.50",
                PackmAhUsed: "0.00",
                PackCurrentDraw: "0.00"
            }
        );
        hooks.updateTelemetry({});
        assert.equal(byTelemetry(harness, "PackConnected").textContent, "0 / 4");
        assert.equal(byTelemetry(harness, "PackAvgVoltage").textContent, "0.00");
    });

    it("debounces setting changes and sends scaled, clamped values once", async () => {
        const harness = createHarness();
        harness.context.powerBatteryTestHooks.attachUpdateListeners();
        const minVoltage = bySetting(harness, "MinCellVoltage");

        minVoltage.value = "4.1";
        minVoltage.dispatch("change");
        minVoltage.value = "4.4";
        minVoltage.dispatch("change");
        await new Promise(resolve => setTimeout(resolve, 200));
        assert.deepEqual(harness.calls.filter(call => call[0] === "updateValue"), []);

        await new Promise(resolve => setTimeout(resolve, 180));
        assert.deepEqual(
            harness.calls.filter(call => call[0] === "updateValue"),
            [["updateValue", "MinCellVoltage", "4400"]]
        );

        minVoltage.value = "9";
        minVoltage.dispatch("change");
        await new Promise(resolve => setTimeout(resolve, 350));
        assert.equal(minVoltage.value, "6");
        assert.deepEqual(
            harness.calls.filter(call => call[0] === "updateValue"),
            [
                ["updateValue", "MinCellVoltage", "4400"],
                ["updateValue", "MinCellVoltage", "6000"]
            ]
        );
    });

    it("does not resend an unchanged value and skips invalid numeric values", async () => {
        const harness = createHarness();
        const capacity = bySetting(harness, "BatteryCapacity");

        capacity.value = "12000";
        await harness.context.powerBatteryTestHooks.sendUpdate(capacity);
        await harness.context.powerBatteryTestHooks.sendUpdate(capacity);
        capacity.value = "";
        await harness.context.powerBatteryTestHooks.sendUpdate(capacity);
        capacity.value = "not-a-number";
        await harness.context.powerBatteryTestHooks.sendUpdate(capacity);

        assert.deepEqual(
            harness.calls.filter(call => call[0] === "updateValue"),
            [["updateValue", "BatteryCapacity", "12000"]]
        );
    });

    it("sends selected dropdown text and reports update errors", async () => {
        const harness = createHarness();
        const source = new MockElement({
            tagName: "select",
            dataset: { setting: "VoltMeterSource" },
            value: "adc"
        });
        source.options = [
            { text: "ESC Telemetry", value: "esc" },
            { text: "Onboard ADC", value: "adc" }
        ];

        await harness.context.powerBatteryTestHooks.sendUpdate(source);
        assert.deepEqual(
            harness.calls.filter(call => call[0] === "updateValue"),
            [["updateValue", "VoltMeterSource", "Onboard ADC"]]
        );

        harness.context.window.backendAPI.updateValue = async () =>
            JSON.stringify({ ERROR: "Setting rejected" });
        source.value = "esc";
        await harness.context.powerBatteryTestHooks.sendUpdate(source);
        assert.deepEqual(harness.errors, ["Setting rejected"]);
    });
});

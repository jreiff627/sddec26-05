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
        this._textContent = String(textContent);
        this.min = "";
        this.max = "";
        this.checked = false;
        this.options = [];
        this.listeners = new Map();
        const classes = new Set(className.split(/\s+/).filter(Boolean));
        this.classList = {
            add: name => classes.add(name),
            remove: name => classes.delete(name),
            contains: name => classes.has(name),
            toggle: (name, force) => {
                const enabled = force === undefined ? !classes.has(name) : force;
                if (enabled) classes.add(name);
                else classes.delete(name);
                return enabled;
            }
        };
    }

    addEventListener(type, callback) {
        const callbacks = this.listeners.get(type) || [];
        callbacks.push(callback);
        this.listeners.set(type, callbacks);
    }

    async dispatch(type) {
        await Promise.all((this.listeners.get(type) || []).map(callback =>
            callback.call(this, { type, target: this })));
    }

    get textContent() { return this._textContent; }
    set textContent(value) { this._textContent = String(value); }
}

function parseAttributes(markup) {
    return Object.fromEntries(
        [...markup.matchAll(/([\w-]+)="([^"]*)"/g)].map(([, key, value]) => [key, value])
    );
}

function createHarness({ response = {} } = {}) {
    const html = fs.readFileSync(path.join(appRoot, "HTML", "motors.html"), "utf8")
        .replace(/<!--[\s\S]*?-->/g, "");
    const settings = [...html.matchAll(/<input\b([^>]*)>/gi)].map(([, markup]) => {
        const attributes = parseAttributes(markup);
        const dataset = Object.fromEntries(
            Object.entries(attributes)
                .filter(([key]) => key.startsWith("data-"))
                .map(([key, value]) => [
                    key.slice(5).replace(/-([a-z])/g, (_, letter) => letter.toUpperCase()),
                    value
                ])
        );
        const element = new MockElement({
            tagName: "input",
            id: attributes.id,
            type: attributes.type,
            dataset,
            value: attributes.value || ""
        });
        element.min = attributes.min || "";
        element.max = attributes.max || "";
        return element;
    });

    const elements = new Map(settings.filter(element => element.id).map(element => [element.id, element]));
    for (const id of ["motorStatus", "val1", "val2", "val3", "val4", "valMaster"]) {
        const match = html.match(new RegExp(`<span\\b([^>]*\\bid="${id}"[^>]*)>([\\s\\S]*?)<\\/span>`, "i"));
        const attributes = match ? parseAttributes(match[1]) : {};
        elements.set(id, new MockElement({
            tagName: "span",
            id,
            textContent: match ? match[2].replace(/<[^>]*>/g, "").trim() : "",
            className: attributes.class || ""
        }));
    }
    for (const id of ["sliderArea", "quadDiagram"]) {
        const match = html.match(new RegExp(`<([\\w-]+)\\b([^>]*\\bid="${id}"[^>]*)>`, "i"));
        const attributes = match ? parseAttributes(match[2]) : {};
        elements.set(id, new MockElement({
            tagName: match ? match[1] : "div",
            id,
            className: attributes.class || ""
        }));
    }

    const telemetry = [];
    const listeners = new Map();
    const calls = [];
    const errors = [];
    const document = {
        getElementById: id => elements.get(id) || null,
        querySelector(selector) {
            const match = selector.match(/data-setting=["']([^"']+)/);
            return match ? settings.find(element => element.dataset.setting === match[1]) || null : null;
        },
        querySelectorAll(selector) {
            if (selector === "[data-setting]") return settings;
            if (selector === "[data-telemetry]") return telemetry;
            if (selector.startsWith("[data-setting]:not(")) {
                return settings.filter(element =>
                    !("cacheOnly" in element.dataset) && !("customSend" in element.dataset));
            }
            return [];
        },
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
    const sourcePath = path.join(appRoot, "Components", "motors.js");
    const source = fs.readFileSync(sourcePath, "utf8");
    vm.runInNewContext(`${source}
        globalThis.motorTestHooks = {
            refreshBackendStatus, flattenMotorData, populateSettings, updateTelemetry,
            attachUpdateListeners, sendUpdate, disableMotorStopIfNeeded
        };`, context, { filename: sourcePath });

    return { calls, context, elements, errors, listeners, settings, telemetry };
}

const bySetting = (harness, key) =>
    harness.settings.find(element => element.dataset.setting === key);
const byId = (harness, id) => harness.elements.get(id);
const updates = harness => harness.calls.filter(call => call[0] === "updateValue");

const motorResponse = {
    "Motor Direction": { Reversed: 1 },
    "ESC / Motor Features": {
        "ESC Protocol": { DShot600: 2 },
        "Motor Stop": { Enabled: 1 },
        "Separate Telemetry Wire": { Enabled: 1 },
        "Bidirectional DShot": { Enabled: 0 },
        "Motor Poles": { Fourteen: 14 },
        "Motor Idle Percentage": 12
    },
    "Motor Control Enable": { Enabled: 1 },
    "Motor Outputs": {
        "Motor 1": 480,
        "Motor 2": 520,
        "Motor 3": 560,
        "Motor 4": 600,
        "Master": 560
    }
};

describe("Motors page", () => {
    it("loads motor direction, ESC features, controls, outputs, and telemetry", async () => {
        const harness = createHarness({ response: motorResponse });

        await harness.context.motorTestHooks.refreshBackendStatus();

        assert.ok(harness.calls.some(call =>
            call[0] === "populateAll" && call[1] === "GetMotorPage"));
        assert.equal(bySetting(harness, "motorDirection").checked, true);
        assert.equal(bySetting(harness, "motorStop").checked, true);
        assert.equal(bySetting(harness, "escSensor").checked, true);
        assert.equal(bySetting(harness, "SetMotorControlEnable").checked, true);
        assert.deepEqual(
            ["motor1", "motor2", "motor3", "motor4", "masterMotor"]
                .map(key => bySetting(harness, key).value),
            ["480", "520", "560", "600", "560"]
        );
        assert.equal(byId(harness, "quadDiagram").classList.contains("reversed"), true);

        const telemetryDisplay = new MockElement({ dataset: { telemetry: "motorRpm" } });
        harness.telemetry.push(telemetryDisplay);
        harness.context.motorTestHooks.updateTelemetry({ motorRpm: 1420 });
        assert.equal(telemetryDisplay.textContent, "1420");
    });

    it("shows errors for missing, explicit error, malformed, and empty responses", async () => {
        const responses = [
            [null, undefined],
            [{ ERROR: "Motor page unavailable" }, "Motor page unavailable"],
            ["not JSON", "Unexpected response from backend"],
            [{}, "Unexpected response from backend"]
        ];

        for (const [response, expectedMessage] of responses) {
            const harness = createHarness({ response });
            await harness.context.motorTestHooks.refreshBackendStatus();
            assert.deepEqual(harness.errors, [expectedMessage]);
        }
    });

    it("toggles the enable label and slider disabled state using only the mocked backend", async () => {
        const harness = createHarness();
        const enable = bySetting(harness, "SetMotorControlEnable");
        const sliderArea = byId(harness, "sliderArea");

        enable.checked = true;
        await enable.dispatch("change");
        assert.equal(byId(harness, "motorStatus").textContent, "ON");
        assert.equal(sliderArea.classList.contains("sliders-disabled"), false);
        assert.deepEqual(updates(harness), [["updateValue", "SetMotorControlEnable", "1"]]);

        enable.checked = false;
        await enable.dispatch("change");
        assert.equal(byId(harness, "motorStatus").textContent, "OFF");
        assert.equal(sliderArea.classList.contains("sliders-disabled"), true);
        assert.ok(updates(harness).some(call =>
            call[1] === "SetMotorControlDisable" && call[2] === "0"));
        assert.ok(updates(harness).some(call =>
            call[1] === "SetMotorThrottleMaster" && call[2] === "0"));
    });

    it("copies master slider movement to each motor slider and readout", () => {
        const harness = createHarness();
        const hooks = harness.context.motorTestHooks;
        hooks.attachUpdateListeners();
        const master = bySetting(harness, "masterMotor");

        master.value = "900";
        master.dispatch("input");

        assert.deepEqual(
            ["SetMotorOneThrottle", "SetMotorTwoThrottle", "SetMotorThreeThrottle", "SetMotorFourThrottle"]
                .map(id => byId(harness, id).value),
            ["900", "900", "900", "900"]
        );
        assert.deepEqual(
            ["val1", "val2", "val3", "val4", "valMaster"]
                .map(id => byId(harness, id).textContent),
            ["900", "900", "900", "900", "900"]
        );
    });

    it("turns Motor Stop off and sends its mapped command when a throttle moves", async () => {
        const harness = createHarness();
        const motorStop = bySetting(harness, "motorStop");
        motorStop.checked = true;
        motorStop.dataset.lastValue = "1";
        const throttle = byId(harness, "SetMotorOneThrottle");

        throttle.dispatch("input");
        await new Promise(resolve => setImmediate(resolve));

        assert.equal(motorStop.checked, false);
        assert.deepEqual(updates(harness), [["updateValue", "ReleaseMotorStop", "0"]]);
    });

    it("maps setting changes to commands and suppresses duplicate updates", async () => {
        const harness = createHarness();
        const hooks = harness.context.motorTestHooks;
        const reverse = bySetting(harness, "motorDirection");
        reverse.checked = true;
        await hooks.sendUpdate(reverse);
        await hooks.sendUpdate(reverse);

        const sensor = bySetting(harness, "escSensor");
        sensor.checked = true;
        await hooks.sendUpdate(sensor);

        assert.deepEqual(updates(harness), [
            ["updateValue", "SetMotorsRevered", "1"],
            ["updateValue", "SetUARTTelemetryLineEnabled", "1"]
        ]);
    });

    it("debounces setting input and sends only the final motor value", async () => {
        const harness = createHarness();
        harness.context.motorTestHooks.attachUpdateListeners();
        const master = bySetting(harness, "masterMotor");

        master.value = "700";
        master.dispatch("input");
        master.value = "800";
        master.dispatch("input");
        await new Promise(resolve => setTimeout(resolve, 350));

        assert.deepEqual(updates(harness), [["updateValue", "SetMotorThrottleMaster", "800"]]);
    });
});

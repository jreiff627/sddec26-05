const { describe, it } = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

const appRoot = path.join(__dirname, "..");

class Element {
    constructor({ tagName = "span", id = "", dataset = {}, value = "", textContent = "--" } = {}) {
        this.tagName = tagName.toUpperCase();
        this.id = id;
        this.dataset = { ...dataset };
        this.value = value;
        this.textContent = textContent;
        this.options = [];
        this.listeners = new Map();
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

function createHarness({ response = { SetupPortPageValues: {} } } = {}) {
    const telemetryKeys = [
        "Heading", "Roll", "Pitch", "Yaw", "Temp", "Pressure",
        "FirmwareVersion", "I2CPorts", "SPIPorts", "UARTPorts"
    ];
    const telemetry = telemetryKeys.map(key => new Element({ dataset: { telemetry: key } }));
    const settings = [
        new Element({ tagName: "select", id: "SetCurrentView", value: "Front (Y Axis) View" }),
        new Element({ tagName: "select", id: "SelectAngleMode", value: "Degrees" })
    ];
    settings[0].options = [
        { text: "Front (Y Axis) View", value: "Front (Y Axis) View" },
        { text: "Angled View", value: "Angled View" }
    ];
    settings[1].options = [{ text: "Degrees", value: "Degrees" }, { text: "Radians", value: "Radians" }];
    const buttons = ["GetGyroCal", "GetAccelCal", "GetMagCal", "GetResetCalToDefault"]
        .map(action => new Element({ tagName: "button", dataset: { action } }));
    const elements = [...telemetry, ...settings, ...buttons];
    const byId = new Map(elements.filter(element => element.id).map(element => [element.id, element]));
    const listeners = new Map();
    const calls = [];
    const camera = {
        position: { set(...values) { camera.position.values = values; }, values: [] },
        lookAt(...values) { camera.lookAtValues = values; }
    };
    const THREE = {
        Object3D: { DEFAULT_UP: { set() { } } },
        Scene: class { constructor() { this.background = null; } add() { } },
        Color: class { },
        PerspectiveCamera: class { constructor() { this.position = camera.position; this.lookAt = camera.lookAt; } },
        WebGLRenderer: class { constructor() { this.domElement = {}; } setSize() { } render() { } },
        GridHelper: class { constructor() { this.rotation = {}; } },
        AxesHelper: class constructor { },
        DirectionalLight: class { constructor() { this.position = { set() { } }; } },
        AmbientLight: class { },
        Quaternion: class { set(...values) { this.values = values; } },
        Box3: class { setFromObject() { return this; } getCenter() { return {}; } },
        Vector3: class { },
        MeshStandardMaterial: class { },
        TextureLoader: class { }
    };
    const FBXLoader = class { load() { } };
    const document = {
        getElementById: id => id === "gyro-3d-view" ? { appendChild() { } } : byId.get(id),
        querySelector: selector => {
            const match = selector.match(/data-telemetry=['"]([^'"]+)/);
            return match ? telemetry.find(element => element.dataset.telemetry === match[1]) : null;
        },
        querySelectorAll: selector => {
            if (selector === "[data-telemetry]") return telemetry;
            if (selector === "[data-setting]") return [];
            if (selector === "[data-action]") return buttons;
            return [];
        },
        addEventListener: (type, callback) => listeners.set(`document:${type}`, callback)
    };
    const window = {
        addEventListener: (type, callback) => listeners.set(`window:${type}`, callback),
        backendAPI: {
            async populateAll(command) {
                calls.push(["populateAll", command]);
                return response;
            },
            async updateValue(command, payload) {
                calls.push(["updateValue", command, payload]);
                return { ok: true };
            },
            onStreamData(callback) { calls.push(["onStreamData"]); listeners.set("streamData", callback); },
            offStreamData() { calls.push(["offStreamData"]); },
            async startStreaming(command) { calls.push(["startStreaming", command]); },
            async stopStreaming() { calls.push(["stopStreaming"]); }
        }
    };
    const context = {
        window, document, console, THREE, FBXLoader, MathUtils: {
            degToRad: value => value * Math.PI / 180
        },
        restoreCachedConfiguration: async () => { },
        showError: message => calls.push(["showError", message]),
        setDropdownByText: (select, text) => { select.value = text; },
        requestAnimationFrame: () => { }
    };
    const sourcePath = path.join(appRoot, "Components", "setupAndPort.js");
    const source = fs.readFileSync(sourcePath, "utf8")
        .replace("import * as THREE from 'three';", "")
        .replace("import { FBXLoader } from 'three/addons/loaders/FBXLoader.js';", "")
        .replace("import { MathUtils } from 'three';", "");
    vm.runInNewContext(`${source}
        globalThis.setupTestHooks = {
            refreshBackendStatus, updateFCInfo, populateSettings, updateTelemetry,
            setAngledView, setYAxisView
        };`, context, { filename: sourcePath });
    return { calls, context, telemetry, settings, buttons, listeners, camera };
}

function initialize(harness) {
    return harness.listeners.get("document:DOMContentLoaded")();
}

describe("Setup and Ports page", () => {
    it("requests setup data, registers streaming, and starts the quaternion stream", async () => {
        const harness = createHarness();
        await initialize(harness);
        assert.deepEqual(harness.calls.slice(0, 2), [
            ["onStreamData"],
            ["startStreaming", "StartStreamingQuaternionData"]
        ]);
        assert.ok(harness.calls.some(call =>
            call[0] === "populateAll" && call[1] === "GetSetupPortPageData"));
        assert.equal(harness.listeners.has("streamData"), true);
    });

    it("populates telemetry and ports, and shows errors for missing or error responses", async () => {
        const harness = createHarness({
            response: {
                SetupPortPageValues: {
                    I2CPorts: "I2C1", SPIPorts: "SPI1", UARTPorts: "UART1",
                    FirmwareVersion: "1.20"
                }
            }
        });
        await harness.context.setupTestHooks.refreshBackendStatus();
        assert.equal(harness.telemetry.find(e => e.dataset.telemetry === "I2CPorts").textContent, "I2C1");
        assert.equal(harness.telemetry.find(e => e.dataset.telemetry === "SPIPorts").textContent, "SPI1");
        assert.equal(harness.telemetry.find(e => e.dataset.telemetry === "UARTPorts").textContent, "UART1");
        assert.equal(harness.telemetry.find(e => e.dataset.telemetry === "FirmwareVersion").textContent, "1.20");

        for (const response of [null, { ERROR: "Setup unavailable" }]) {
            const errorHarness = createHarness({ response });
            await errorHarness.context.setupTestHooks.refreshBackendStatus();
            assert.deepEqual(errorHarness.calls.find(call => call[0] === "showError"), ["showError", response?.ERROR]);
        }
    });

    it("preserves missing telemetry placeholders", async () => {
        const harness = createHarness();
        await harness.context.setupTestHooks.refreshBackendStatus();
        assert.ok(harness.telemetry.every(element => element.textContent === "--"));
    });

    it("sends calibration commands with empty payloads", async () => {
        const harness = createHarness();
        await initialize(harness);
        for (const button of harness.buttons) button.dispatch("click");
        await new Promise(resolve => setImmediate(resolve));
        assert.deepEqual(
            harness.calls.filter(call => call[0] === "updateValue"),
            [
                ["updateValue", "GetGyroCal", ""],
                ["updateValue", "GetAccelCal", ""],
                ["updateValue", "GetMagCal", ""],
                ["updateValue", "GetResetCalToDefault", ""]
            ]
        );
    });

    it("displays calibration command errors", async () => {
        const harness = createHarness();
        await initialize(harness);
        harness.context.window.backendAPI.updateValue = async () => ({ ERROR: "Calibration failed" });
        harness.buttons[0].dispatch("click");
        await new Promise(resolve => setImmediate(resolve));
        assert.deepEqual(
            harness.calls.find(call => call[0] === "showError"),
            ["showError", "Calibration failed"]
        );
    });

    it("selects front and angled camera views", () => {
        const harness = createHarness();
        harness.settings[0].dispatch("change");
        assert.deepEqual(harness.camera.position.values, [0, 4, 1.5]);
        harness.settings[0].value = "Angled View";
        harness.settings[0].dispatch("change");
        assert.deepEqual(harness.camera.position.values, [2, 2, 2]);

        harness.context.setupTestHooks.setAngledView();
        assert.deepEqual(harness.camera.position.values, [2, 2, 2]);
        harness.context.setupTestHooks.setYAxisView();
        assert.deepEqual(harness.camera.position.values, [0, 4, 1.5]);
    });

    it("displays correct angle mode based on selected units", async () => {
        const harness = createHarness();
        await initialize(harness);
        harness.settings[1].value = "Radians";
        harness.settings[1].dispatch("change");
        harness.context.setupTestHooks.updateFCInfo(90, 0, 0, 0, 0, 0);
        assert.equal(harness.telemetry[1].textContent, "0.50 π rad");

        harness.settings[1].value = "Degrees";
        harness.settings[1].dispatch("change");
        harness.context.setupTestHooks.updateFCInfo(90, 0, 0, 0, 0, 0);
        assert.equal(harness.telemetry[1].textContent, "90.00°");
    });

    it("converts boolean setup telemetry to Yes and No", () => {
        const harness = createHarness();
        harness.context.setupTestHooks.populateSettings({});
        const data = { I2CPorts: true, SPIPorts: "False", UARTPorts: false };
        harness.context.setupTestHooks.populateSettings(data);
        const updateTelemetry = harness.context.setupTestHooks.updateTelemetry;
        assert.equal(typeof updateTelemetry, "function");
        updateTelemetry(data);
        assert.equal(harness.telemetry[7].textContent, "Yes");
        assert.equal(harness.telemetry[8].textContent, "No");
        assert.equal(harness.telemetry[9].textContent, "No");
    });

    it("leaves existing telemetry values unchanged when fields are omitted", () => {
        const harness = createHarness();
        harness.telemetry[0].textContent = "12.34";
        harness.context.setupTestHooks.updateTelemetry({ Roll: 1 });
        assert.equal(harness.telemetry[0].textContent, "12.34");
        assert.equal(harness.telemetry[1].textContent, 1);
    });

    it("handles empty setup response objects without populating fields", async () => {
        const harness = createHarness({ response: {} });
        await harness.context.setupTestHooks.refreshBackendStatus();
        assert.ok(harness.telemetry.every(element => element.textContent === "--"));
        assert.deepEqual(
            harness.calls.find(call => call[0] === "showError"),
            ["showError", undefined]
        );
    });

    it("does not throw when the backend API is unavailable", async () => {
        const harness = createHarness();
        harness.context.window.backendAPI = undefined;
        await assert.doesNotReject(harness.context.setupTestHooks.refreshBackendStatus());
    });

    it("handles stream packets without quaternion data", async () => {
        const harness = createHarness();
        await initialize(harness);
        harness.telemetry[1].textContent = "existing";
        harness.listeners.get("streamData")(null);
        harness.listeners.get("streamData")({});
        harness.listeners.get("streamData")({ Quaternions: null });
        assert.equal(harness.telemetry[1].textContent, "existing");
    });

    it("renders invalid streamed values as placeholders", async () => {
        const harness = createHarness();
        await initialize(harness);
        harness.listeners.get("streamData")({
            Quaternions: {
                W: 1, X: 0, Y: 0, Z: 0,
                Roll: NaN, Pitch: null, Yaw: "not-a-number",
                Heading: undefined, Temp: {}, Pressure: []
            }
        });
        assert.equal(harness.telemetry[0].textContent, "--");
        assert.equal(harness.telemetry[1].textContent, "--");
        assert.equal(harness.telemetry[2].textContent, "--");
        assert.equal(harness.telemetry[3].textContent, "--");
        assert.equal(harness.telemetry[4].textContent, "--");
        assert.equal(harness.telemetry[5].textContent, "--");
    });

    it("contains the expected navigation destinations and active setup link", () => {
        const html = fs.readFileSync(path.join(appRoot, "HTML", "setupAndPort.html"), "utf8");
        const nav = html.match(/<nav[\s\S]*?<\/nav>/i)[0].replace(/<!--[\s\S]*?-->/g, "");
        assert.deepEqual(
            [...nav.matchAll(/<a href="([^"]+)"[^>]*>/g)].map(match => match[1]),
            [
                "index.html", "setupAndPort.html", "powerBattery.html", "motors.html",
                "receiver.html", "loadAndSave.html", "log.html"
            ]
        );
        assert.match(nav, /<a href="setupAndPort\.html" class="active">/);
    });

    it("shows calibration controls and all telemetry fields in the page markup", () => {
        const html = fs.readFileSync(path.join(appRoot, "HTML", "setupAndPort.html"), "utf8");
        for (const action of ["GetGyroCal", "GetAccelCal", "GetMagCal", "GetResetCalToDefault"]) {
            assert.match(html, new RegExp(`data-action="${action}"`));
        }
        for (const field of [
            "Heading", "Roll", "Pitch", "Yaw", "Temp", "Pressure",
            "FirmwareVersion", "I2CPorts", "SPIPorts", "UARTPorts"
        ]) {
            assert.match(html, new RegExp(`data-telemetry="${field}"`));
        }
    });

    it("selects the expected default front camera view", () => {
        const harness = createHarness();
        assert.deepEqual(harness.camera.position.values, [0, 4, 1.5]);
        harness.context.setupTestHooks.setAngledView();
        assert.deepEqual(harness.camera.position.values, [2, 2, 2]);
        harness.context.setupTestHooks.setYAxisView();
        assert.deepEqual(harness.camera.position.values, [0, 4, 1.5]);
    });

    it("formats angles as degrees or multiples of pi radians", () => {
        const harness = createHarness();
        harness.listeners.get("document:DOMContentLoaded")();
        harness.context.setupTestHooks.updateFCInfo(90, -45, 0, 12.345, 21.25, 1013.26);
        assert.equal(harness.telemetry[1].textContent, "90.00°");
        assert.equal(harness.telemetry[2].textContent, "-45.00°");
        assert.equal(harness.telemetry[3].textContent, "0.00°");

        harness.settings[1].value = "Radians";
        harness.settings[1].dispatch("change");
        harness.context.setupTestHooks.updateFCInfo(90, -45, 0, 0, 0, 0);
        assert.equal(harness.telemetry[1].textContent, "0.50 π rad");
        assert.equal(harness.telemetry[2].textContent, "-0.25 π rad");
    });

    it("formats heading, temperature, and pressure with intended precision", () => {
        const harness = createHarness();
        harness.context.setupTestHooks.updateFCInfo(0, 0, 0, 12.345, 21.25, 1013.26);
        assert.equal(harness.telemetry[0].textContent, "12.35");
        assert.equal(harness.telemetry[4].textContent, "21.3 °C");
        assert.equal(harness.telemetry[5].textContent, "1013.3 Pa");
    });

    it("updates telemetry stream displays and rejects incomplete or nonnumeric values", () => {
        const harness = createHarness();
        harness.listeners.get("document:DOMContentLoaded")();
        harness.listeners.get("streamData")({
            Quaternions: { W: 1, X: 0, Y: 0, Z: 0, Roll: 1, Pitch: 2, Yaw: 3, Heading: 4, Temp: 5, Pressure: 6 }
        });
        assert.equal(harness.telemetry[1].textContent, "1.00°");
        assert.equal(harness.telemetry[0].textContent, "4.00");
        assert.equal(harness.telemetry[4].textContent, "5.0 °C");
        harness.listeners.get("streamData")({ Quaternions: { Roll: "bad" } });
        assert.equal(harness.telemetry[1].textContent, "--");
        assert.equal(harness.telemetry[2].textContent, "--");
    });

    it("unregisters stream listeners and stops streaming on pagehide", async () => {
        const harness = createHarness();
        harness.listeners.get("window:pagehide")();
        await new Promise(resolve => setImmediate(resolve));
        assert.deepEqual(
            harness.calls.filter(call => ["offStreamData", "stopStreaming"].includes(call[0])),
            [["offStreamData"], ["stopStreaming"]]
        );
    });
});

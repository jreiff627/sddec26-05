const { describe, it } = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const vm = require("node:vm");

class MockElement {
    constructor({ tagName = "INPUT", type = "text", id = "", dataset = {}, options = [] } = {}) {
        this.tagName = tagName;
        this.type = type;
        this.id = id;
        this.dataset = dataset;
        this.options = options;
        this.value = "";
        this.checked = false;
        this.textContent = "";
        this.attributes = {};
        this.classList = {
            values: new Set(),
            contains: value => this.classList.values.has(value),
            add: value => this.classList.values.add(value)
        };
    }

    setAttribute(name, value) {
        this.attributes[name] = value;
    }

    matches(selector) {
        return selector === "[data-setting][data-group]" &&
            this.dataset.setting !== undefined &&
            this.dataset.group !== undefined;
    }
}

function createHarness(cached) {
    const controls = [
        new MockElement({
            tagName: "SELECT",
            id: "escProtocol",
            dataset: { setting: "escProtocol", group: "motors" },
            options: [
                { value: "0", textContent: "DShot150" },
                { value: "1", textContent: "DShot300" }
            ]
        }),
        new MockElement({
            type: "number",
            dataset: { setting: "BatteryCapacity", group: "battery" }
        }),
        new MockElement({
            type: "checkbox",
            dataset: { setting: "motorStop", group: "motors" }
        }),
        new MockElement({
            tagName: "SELECT",
            id: "telemetryMetric",
            dataset: { sessionKey: "telemetryMetric" },
            options: [{ value: "voltage", textContent: "Voltage" }]
        })
    ];
    const listeners = new Map();
    const storage = new Map();
    const document = {
        createElement: () => new MockElement({ tagName: "SPAN" }),
        querySelectorAll(selector) {
            if (selector === "select") return controls.filter(control => control.tagName === "SELECT");
            if (selector === "select:not([data-setting][data-group])") {
                return controls.filter(control =>
                    control.tagName === "SELECT" && !control.matches("[data-setting][data-group]")
                );
            }
            if (selector === "[data-setting][data-group]") {
                return controls.filter(control => control.matches(selector));
            }
            return [];
        },
        addEventListener(type, callback) {
            listeners.set(type, callback);
        }
    };
    const window = {
        sessionStorage: {
            getItem: key => storage.get(key) || null,
            setItem: (key, value) => storage.set(key, value)
        },
        backendAPI: {
            async getCachedConfiguration() {
                return cached;
            },
            async cacheConfiguration() {
                return true;
            }
        }
    };
    const sourcePath = require.resolve("../Components/configurationState");
    const source = fs.readFileSync(sourcePath, "utf8");
    const context = { window, document, console };
    vm.runInNewContext(
        `${source}\nglobalThis.configurationStateTestHooks = { restoreCachedConfiguration, cacheChangedConfigurationSetting };`,
        context,
        { filename: sourcePath }
    );
    return { controls, listeners, context };
}

describe("configuration state", () => {
    it("restores cached select, number, and checkbox values", async () => {
        const harness = createHarness({
            motors: { escProtocol: "DShot300", motorStop: "1" },
            battery: { BatteryCapacity: 4200 }
        });

        await harness.context.configurationStateTestHooks.restoreCachedConfiguration();

        assert.equal(harness.controls[0].value, "1");
        assert.equal(harness.controls[1].value, "4200");
        assert.equal(harness.controls[2].checked, true);
    });

    it("marks uncached configuration selects and tracks UI-only selections", async () => {
        const harness = createHarness({ motors: {} });
        await harness.context.configurationStateTestHooks.restoreCachedConfiguration();
        assert.equal(harness.controls[0].value, "");
        assert.equal(harness.controls[3].value, "");

        harness.controls[3].value = "voltage";
        harness.context.configurationStateTestHooks.cacheChangedConfigurationSetting(harness.controls[3]);
        await harness.context.configurationStateTestHooks.restoreCachedConfiguration();
        assert.equal(harness.controls[3].value, "voltage");
    });
});

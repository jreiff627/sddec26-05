const { describe, it } = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const vm = require("node:vm");
const { TextEncoder } = require("node:util");

class MockElement {
    constructor(dataset = {}) {
        this.dataset = dataset;
        this.textContent = "";
        this.value = "";
        this.hidden = false;
        this.listeners = new Map();
        this.children = [];
        this.classList = {
            values: new Set(),
            add: value => this.classList.values.add(value),
            remove: value => this.classList.values.delete(value),
            contains: value => this.classList.values.has(value)
        };
    }

    addEventListener(type, callback) {
        if (!this.listeners.has(type)) this.listeners.set(type, new Set());
        this.listeners.get(type).add(callback);
    }

    removeEventListener(type, callback) {
        this.listeners.get(type)?.delete(callback);
    }

    async dispatch(type) {
        const event = { type };
        const callbacks = [...(this.listeners.get(type) || [])];
        return Promise.all(callbacks.map(callback => callback(event)));
    }

    click() {
        return this.dispatch("click");
    }

    close(returnValue) {
        this.returnValue = returnValue;
        return this.dispatch("close");
    }

    showModal() {
        this.onShow?.();
    }

    replaceChildren(...children) {
        this.children = children;
    }

    append(...children) {
        this.children.push(...children);
    }
}

function parseInputElements(markup, tagName = "INPUT") {
    const attributes = [...markup.matchAll(/([:\w-]+)(?:="([^"]*)")?/g)];
    const values = Object.fromEntries(attributes.map(([, key, value]) => [key, value ?? ""]));
    const dataset = {};
    for (const [key, value] of Object.entries(values)) {
        if (key.startsWith("data-")) {
            const name = key.slice(5).replace(/-([a-z])/g, (_, letter) => letter.toUpperCase());
            dataset[name] = value;
        }
    }

    const options = [...markup.matchAll(/<option\b([^>]*)>([^<]*)<\/option>/gi)].map(([, optionMarkup, text]) => {
        const optionAttributes = Object.fromEntries(
            [...optionMarkup.matchAll(/([:\w-]+)(?:="([^"]*)")?/g)]
                .map(([, key, value]) => [key, value ?? ""])
        );
        return {
            value: optionAttributes.value || text.trim(),
            textContent: text
        };
    });

    return {
        dataset,
        type: values.type || "text",
        tagName,
        options,
        getAttribute: name => Object.prototype.hasOwnProperty.call(values, name) ? values[name] : null,
        hasAttribute: name => Object.prototype.hasOwnProperty.call(values, name)
    };
}

function createHarness({ cachedSettings = {}, sourceMarkup = "", onSaveReview } = {}) {
    const elements = new Map();
    const previewElements = [];
    const calls = [];
    const dialogs = ["saveReviewDialog", "configurationReviewDialog"];
    const element = id => {
        if (!elements.has(id)) elements.set(id, new MockElement());
        return elements.get(id);
    };
    for (const id of [
        "saveConfiguration", "loadConfiguration", "configurationFile",
        "configurationFileName", "configurationStatus", "saveReviewDialog",
        "confirmSaveConfiguration", "cancelSaveConfiguration",
        "cancelSaveConfigurationFooter", "configurationReviewDialog",
        "configurationReviewTitle", "configurationReviewSummary",
        "configurationReviewSettings", "configurationReviewSkippedSection",
        "configurationReviewSkipped", "applyConfiguration",
        "cancelConfiguration", "cancelConfigurationFooter"
    ]) {
        element(id);
    }
    for (const id of dialogs) {
        element(id).onShow = () => {
            if (id === "saveReviewDialog") onSaveReview?.(elements);
        };
    }

    const backendAPI = {
        async getCachedConfiguration() {
            calls.push(["getCachedConfiguration"]);
            return cachedSettings;
        },
        async getConfigurationSourceHtml() {
            calls.push(["getConfigurationSourceHtml"]);
            return { TestPage: sourceMarkup };
        },
        async saveConfiguration(configuration) {
            calls.push(["saveConfiguration", configuration]);
            return { canceled: false };
        },
        async populateAll(command) {
            calls.push(["populateAll", command]);
            return { Connected: true };
        },
        async updateValue(command, value) {
            calls.push(["updateValue", command, value]);
            return { ok: true };
        },
        async cacheConfiguration(updates, displayLabels) {
            calls.push(["cacheConfiguration", updates, displayLabels]);
            cachedSettings = {
                ...cachedSettings,
                ...updates,
                displayLabels: { ...cachedSettings.displayLabels, ...displayLabels }
            };
            return true;
        }
    };

    const document = {
        getElementById: element,
        querySelectorAll(selector) {
            assert.equal(selector, "[data-setting][data-group][data-source-page]");
            return previewElements;
        },
        createElement: () => new MockElement(),
        createTextNode: text => ({ textContent: text }),
        addEventListener() { }
    };
    class DOMParser {
        parseFromString(markup) {
            return {
                querySelectorAll: selector => {
                    assert.equal(selector, "[data-setting][data-group]");
                    return [
                        ...markup.matchAll(/<input\b[^>]*>/gi)
                    ].map(([inputMarkup]) => parseInputElements(inputMarkup))
                        .concat([...markup.matchAll(/<select\b[^>]*>[\s\S]*?<\/select>/gi)]
                            .map(([selectMarkup]) => parseInputElements(selectMarkup, "SELECT")));
                }
            };
        }
    }

    const context = {
        window: { backendAPI, OSCARConfigurationImport: require("../Components/configurationImport") },
        document,
        DOMParser,
        TextEncoder,
        SyntaxError,
        Date,
        JSON,
        console,
        showError: message => calls.push(["showError", message])
    };
    const sourcePath = require.resolve("../Components/loadAndSave");
    const source = fs.readFileSync(sourcePath, "utf8");
    vm.runInNewContext(
        `${source}\nglobalThis.loadSaveTestHooks = { collectCurrentConfiguration, refreshConfigurationPreview, importConfigurationFile };`,
        context,
        { filename: sourcePath }
    );

    return { calls, context, elements, previewElements };
}

function makeFile(configuration, name = "settings.json") {
    const content = typeof configuration === "string" ? configuration : JSON.stringify(configuration);
    return {
        name,
        size: Buffer.byteLength(content),
        async text() {
            return content;
        }
    };
}

const validSourceMarkup =
    '<input type="number" data-setting="Throttle" data-group="motors" data-cmd="SetThrottle" min="0" max="100">';

describe("Load & Save page", () => {
    it("collects a versioned configuration without display-only labels", async () => {
        const harness = createHarness({
            cachedSettings: {
                motors: { Throttle: 50, mixerType: "QUAD X", motorStop: "1", escSensor: "1" },
                displayLabels: { motors: { Throttle: "Half" } }
            }
        });
        harness.previewElements.push(new MockElement({
            setting: "Throttle",
            group: "motors",
            sourcePage: "Motors"
        }));

        const result = await harness.context.loadSaveTestHooks.collectCurrentConfiguration();

        assert.equal(result.formatVersion, 1);
        assert.equal(typeof result.savedAt, "string");
        assert.deepEqual(JSON.parse(JSON.stringify(result.settings)), {
            motors: { Throttle: 50 }
        });
    });

    it("blocks saving until settings from every source page are cached", async () => {
        const harness = createHarness({
            cachedSettings: { motors: { Throttle: 50 } }
        });
        harness.previewElements.push(
            new MockElement({ setting: "Throttle", group: "motors", sourcePage: "Motors" }),
            new MockElement({ setting: "PilotName", group: "config", sourcePage: "Home" })
        );

        await assert.rejects(
            harness.context.loadSaveTestHooks.collectCurrentConfiguration(),
            { message: "Open these pages to load their settings before saving: Home." }
        );
        assert.equal(harness.calls.some(([name]) => name === "saveConfiguration"), false);
    });

    it("shows cached display labels and marks missing preview values as unset", async () => {
        const harness = createHarness({
            cachedSettings: {
                motors: { escProtocol: 1 },
                displayLabels: { motors: { escProtocol: "DShot300" } }
            }
        });
        const present = new MockElement({ setting: "escProtocol", group: "motors" });
        const missing = new MockElement({ setting: "PilotName", group: "config" });
        harness.previewElements.push(present, missing);

        await harness.context.loadSaveTestHooks.refreshConfigurationPreview();

        assert.equal(present.textContent, "DShot300");
        assert.equal(present.classList.contains("is-unset"), false);
        assert.equal(missing.textContent, "Unset");
        assert.equal(missing.classList.contains("is-unset"), true);
    });

    it("saves only after confirmation and skips save when the review is canceled", async () => {
        const harness = createHarness({
            cachedSettings: { motors: { Throttle: 50 } },
            onSaveReview(elements) {
                elements.get("cancelSaveConfiguration").click();
            }
        });
        harness.previewElements.push(
            new MockElement({ setting: "Throttle", group: "motors", sourcePage: "Motors" })
        );

        await harness.elements.get("saveConfiguration").click();
        assert.equal(harness.calls.some(([name]) => name === "saveConfiguration"), false);
    });

    it("does not call saveConfiguration until the review is confirmed", async () => {
        const harness = createHarness({
            cachedSettings: { motors: { Throttle: 50 } },
            onSaveReview(elements) {
                elements.get("confirmSaveConfiguration").click();
            }
        });
        harness.previewElements.push(
            new MockElement({ setting: "Throttle", group: "motors", sourcePage: "Motors" })
        );

        await harness.elements.get("saveConfiguration").click();

        const saveCall = harness.calls.find(([name]) => name === "saveConfiguration");
        assert.deepEqual(JSON.parse(JSON.stringify(saveCall[1].settings)), {
            motors: { Throttle: 50 }
        });
    });

    it("rejects invalid file names, oversized files, and malformed JSON before backend calls", async () => {
        const harness = createHarness();
        const importFile = harness.context.loadSaveTestHooks.importConfigurationFile;

        await assert.rejects(importFile(makeFile("{}", "settings.txt")), /Choose an OSCAR/);
        await assert.rejects(importFile({ name: "large.json", size: 1024 * 1024 + 1 }), /1 MB or smaller/);
        await assert.rejects(importFile(makeFile("{", "broken.json")), /valid JSON/);
        assert.equal(harness.calls.length, 0);
    });

    it("checks controller availability before applying a reviewed configuration", async () => {
        const harness = createHarness({
            sourceMarkup: validSourceMarkup
        });
        harness.elements.get("configurationReviewDialog").onShow = () => {
            harness.elements.get("applyConfiguration").click();
        };

        await harness.context.loadSaveTestHooks.importConfigurationFile(makeFile({
            formatVersion: 1,
            settings: { motors: { Throttle: 50 } }
        }));

        assert.deepEqual(
            harness.calls.filter(([name]) => ["populateAll", "updateValue"].includes(name)),
            [
                ["populateAll", "GetHomePageData"],
                ["updateValue", "SetThrottle", "50"]
            ]
        );
        assert.equal(harness.elements.get("configurationStatus").textContent, "Applied 1 setting(s)");
    });

    it("stops after a controller write failure and reports partial progress", async () => {
        const harness = createHarness({
            sourceMarkup:
                '<input type="number" data-setting="First" data-group="motors" data-cmd="SetFirst" min="0" max="100">' +
                '<input type="number" data-setting="Second" data-group="motors" data-cmd="SetSecond" min="0" max="100">'
        });
        harness.elements.get("configurationReviewDialog").onShow = () => {
            harness.elements.get("applyConfiguration").click();
        };
        harness.context.window.backendAPI.updateValue = async (command, value) => {
            harness.calls.push(["updateValue", command, value]);
            return command === "SetSecond" ? { ERROR: "write failed" } : { ok: true };
        };

        await assert.rejects(
            harness.context.loadSaveTestHooks.importConfigurationFile(makeFile({
                formatVersion: 1,
                settings: { motors: { First: 10, Second: 20 } }
            })),
            /Applied 1 of 2 settings\. motors\.Second failed: Applying motors\.Second failed: write failed/
        );

        assert.deepEqual(
            harness.calls.filter(([name]) => name === "updateValue"),
            [
                ["updateValue", "SetFirst", "10"],
                ["updateValue", "SetSecond", "20"]
            ]
        );
        assert.equal(harness.elements.get("configurationStatus").textContent, "Partially applied (1/2)");
    });
});

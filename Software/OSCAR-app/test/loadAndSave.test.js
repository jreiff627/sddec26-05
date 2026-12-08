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

class MockInputLimitElement {
    constructor({ tagName = "div", className = "" } = {}) {
        this.tagName = tagName.toUpperCase();
        this.textContent = "";
        this.attributes = {};
        this.nextElementSibling = null;
        this._className = "";
        this.classes = new Set();
        this.className = className;
        this.classList = {
            add: (...names) => names.forEach(name => this.classes.add(name)),
            remove: (...names) => names.forEach(name => this.classes.delete(name)),
            contains: name => this.classes.has(name)
        };
    }

    get className() { return this._className; }
    set className(value) {
        this._className = String(value);
        this.classes.clear();
        this._className.split(/\s+/).filter(Boolean).forEach(name => this.classes.add(name));
    }

    setAttribute(name, value) { this.attributes[name] = String(value); }
}

class MockLimitedInput extends MockInputLimitElement {
    constructor({ id = "", dataset = {}, value = "", defaultValue = "", min = "", max = "", step = "" } = {}) {
        super({ tagName: "input" });
        this.id = id;
        this.dataset = { ...dataset };
        this.value = value;
        this.defaultValue = defaultValue;
        this.min = min;
        this.max = max;
        this.step = step;
        this.type = "text";
        this.maxLength = -1;
        this.selectionStart = null;
        this.selectionEnd = null;
        this.hintInsertions = [];
    }

    insertAdjacentElement(position, element) {
        this.hintInsertions.push([position, element]);
        this.nextElementSibling = element;
    }
}

function createInputLimitsHarness({ readyState = "loading", withShowError = true } = {}) {
    const inputs = [];
    const labels = new Map();
    const listeners = new Map();
    const errors = [];
    const loggedErrors = [];
    const timers = new Map();
    const clearedTimers = [];
    let nextTimerId = 1;
    const document = {
        readyState,
        querySelectorAll(selector) {
            assert.equal(selector, "input[data-type]");
            return inputs;
        },
        querySelector(selector) {
            const match = selector.match(/^label\[for="([^"]+)"\]$/);
            return match ? labels.get(match[1]) || null : null;
        },
        createElement(tagName) {
            return new MockInputLimitElement({ tagName });
        },
        addEventListener(type, callback, options) {
            const callbacks = listeners.get(type) || [];
            callbacks.push({ callback, options });
            listeners.set(type, callbacks);
        }
    };
    const context = {
        document,
        window: {},
        HTMLInputElement: MockLimitedInput,
        CSS: { escape: value => value },
        TextEncoder,
        console: { error: message => loggedErrors.push(message) },
        setTimeout(callback, delay) {
            const id = nextTimerId++;
            timers.set(id, { callback, delay });
            return id;
        },
        clearTimeout(id) {
            if (id !== undefined && id !== null) {
                clearedTimers.push(id);
                timers.delete(id);
            }
        }
    };
    if (withShowError) context.showError = message => errors.push(message);

    const sourcePath = require.resolve("../Components/inputLimits");
    const source = fs.readFileSync(sourcePath, "utf8");
    vm.runInNewContext(source, context, { filename: sourcePath });

    return {
        context,
        document,
        errors,
        inputs,
        labels,
        listeners,
        loggedErrors,
        timers,
        clearedTimers,
        addInput(options) {
            const input = new MockLimitedInput(options);
            inputs.push(input);
            return input;
        },
        dispatch(type, event) {
            return (listeners.get(type) || []).map(({ callback }) => callback(event));
        }
    };
}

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

    describe("Input limits for Load & Save settings", () => {
        it("applies type ranges and byte maxlength when the document is ready", () => {
            const harness = createInputLimitsHarness();
            const signed = harness.addInput({
                id: "Stick Min",
                dataset: { type: "int8" },
                min: "-200",
                max: "200"
            });
            const scaled = harness.addInput({
                dataset: { type: "int16", scale: "100" },
                min: "-100",
                max: "100"
            });
            const text = harness.addInput({
                dataset: { type: "string", maxBytes: "12" }
            });
            const ignored = harness.addInput({
                dataset: { type: "unknown" }
            });

            assert.equal(signed.min, "-200");
            assert.equal(text.maxLength, -1);
            harness.dispatch("DOMContentLoaded", {});

            assert.equal(signed.min, "-128");
            assert.equal(signed.max, "127");
            assert.equal(scaled.min, "-100");
            assert.equal(scaled.max, "100");
            assert.equal(text.maxLength, 12);
            assert.equal(ignored.min, "");
        });

        it("validates integer types, effective ranges, scales, and labeled errors", () => {
            const harness = createInputLimitsHarness({ readyState: "complete" });
            const validate = harness.context.window.inputLimits.validate;
            const stick = harness.addInput({
                id: "SetStickMin",
                dataset: { type: "int8" },
                min: "-100",
                max: "100"
            });
            harness.labels.set("SetStickMin", { textContent: "Stick Minimum" });

            stick.value = "-100";
            assert.equal(validate(stick), null);
            stick.value = "1.5";
            assert.equal(validate(stick), "Stick Minimum must be a whole number.");
            stick.value = "101";
            assert.equal(validate(stick), "Stick Minimum must be between -100 and 100.");
            stick.value = "";
            assert.equal(validate(stick), "Stick Minimum must be a number.");
            stick.value = "Infinity";
            assert.equal(validate(stick), "Stick Minimum must be a number.");

            const voltage = harness.addInput({
                dataset: { type: "int8", scale: "10", label: "Voltage" },
                min: "-5",
                max: "5"
            });
            voltage.value = "2.5";
            assert.equal(validate(voltage), null);
            voltage.value = "5.1";
            assert.equal(validate(voltage), "Voltage must be between -5 and 5.");

            const unknown = harness.addInput({ dataset: { type: "uint32" }, value: "bad" });
            assert.equal(validate(unknown), null);
        });

        it("limits strings by UTF-8 bytes and shows, reuses, and hides input hints", () => {
            const harness = createInputLimitsHarness({ readyState: "complete" });
            const input = harness.addInput({
                id: "PilotName",
                dataset: { type: "string", maxBytes: "2", setting: "PilotName" },
                value: "é"
            });
            const prevented = [];
            const insert = {
                target: input,
                inputType: "insertText",
                data: "x",
                preventDefault() { prevented.push(true); }
            };

            harness.dispatch("beforeinput", insert);
            assert.deepEqual(prevented, [true]);
            assert.equal(input.classList.contains("input-limit-reached"), true);
            assert.equal(input.nextElementSibling.classList.contains("input-limit-hint"), true);
            assert.equal(input.nextElementSibling.textContent, "PilotName is limited to 2 bytes. Extra characters can't be added.");
            assert.equal(harness.timers.size, 1);

            const hint = input.nextElementSibling;
            harness.dispatch("beforeinput", insert);
            assert.equal(input.nextElementSibling, hint);
            assert.equal(input.hintInsertions.length, 1);
            assert.equal(harness.clearedTimers.length, 1);

            const deletion = { ...insert, inputType: "deleteContentBackward" };
            harness.dispatch("beforeinput", deletion);
            assert.equal(prevented.length, 2);

            harness.dispatch("focusout", { target: input });
            assert.equal(input.classList.contains("input-limit-reached"), false);
            assert.equal(hint.classList.contains("visible"), false);
        });

        it("handles beforeinput selection, non-limited inputs, and unspecified string limits", () => {
            const harness = createInputLimitsHarness({ readyState: "complete" });
            const input = harness.addInput({
                dataset: { type: "string", maxBytes: "4" },
                value: "abcd"
            });
            input.selectionStart = 1;
            input.selectionEnd = 3;
            const events = [];
            harness.dispatch("beforeinput", {
                target: input,
                inputType: "insertFromPaste",
                data: "é",
                preventDefault: () => events.push("prevented")
            });
            assert.deepEqual(events, []);

            input.selectionStart = 4;
            input.selectionEnd = 4;
            harness.dispatch("beforeinput", {
                target: input,
                inputType: "insertText",
                data: "é",
                preventDefault: () => events.push("prevented")
            });
            assert.deepEqual(events, ["prevented"]);

            const noLimit = harness.addInput({ dataset: { type: "string", maxBytes: "invalid" }, value: "a" });
            harness.dispatch("beforeinput", {
                target: noLimit,
                inputType: "insertText",
                data: "long text",
                preventDefault: () => events.push("unexpected")
            });
            const ordinary = new MockInputLimitElement();
            harness.dispatch("beforeinput", {
                target: ordinary,
                inputType: "insertText",
                data: "x",
                preventDefault: () => events.push("unexpected")
            });
            harness.dispatch("beforeinput", {
                target: input,
                inputType: "deleteByCut",
                data: null,
                preventDefault: () => events.push("unexpected")
            });
            assert.deepEqual(events, ["prevented"]);
        });

        it("captures the old value and rejects invalid changes before page listeners run", () => {
            const harness = createInputLimitsHarness({ readyState: "complete" });
            const input = harness.addInput({
                id: "SetStickCenter",
                dataset: { type: "int8", setting: "StickCenter" },
                value: "0",
                defaultValue: "5"
            });
            harness.labels.set("SetStickCenter", { textContent: "Stick Center" });

            harness.dispatch("focusin", { target: input });
            assert.equal(input.dataset.prevValue, "0");

            input.value = "200";
            let stopped = 0;
            harness.dispatch("change", {
                target: input,
                stopPropagation() { stopped++; }
            });
            assert.equal(stopped, 1);
            assert.equal(input.value, "0");
            assert.deepEqual(harness.errors, ["Stick Center must be between -128 and 127."]);

            input.value = "12";
            harness.dispatch("change", {
                target: input,
                stopPropagation() { stopped++; }
            });
            assert.equal(input.dataset.prevValue, "12");
            assert.equal(stopped, 1);

            input.value = "";
            delete input.dataset.prevValue;
            harness.dispatch("change", {
                target: input,
                stopPropagation() { stopped++; }
            });
            assert.equal(input.value, "5");

            const ordinary = new MockInputLimitElement();
            harness.dispatch("focusin", { target: ordinary });
            harness.dispatch("focusout", { target: ordinary });
            harness.dispatch("change", { target: ordinary, stopPropagation() { stopped++; } });
            assert.equal(stopped, 2);
        });

        it("reports invalid string bytes and falls back to console when no error dialog exists", () => {
            const harness = createInputLimitsHarness({ readyState: "complete", withShowError: false });
            const input = harness.addInput({
                id: "PilotName",
                dataset: { type: "string", maxBytes: "2", label: "Pilot name" },
                value: "éé",
                defaultValue: "ok"
            });

            const errorCount = harness.loggedErrors.length;
            harness.dispatch("change", {
                target: input,
                stopPropagation() { }
            });
            assert.equal(input.value, "ok");
            assert.equal(harness.loggedErrors.length, errorCount + 1);
            assert.match(harness.loggedErrors[errorCount], /Pilot name can be at most 2 bytes/);

            const fallbackLabel = harness.addInput({ id: "CustomId", dataset: { type: "uint8" }, value: "bad" });
            assert.equal(
                harness.context.window.inputLimits.validate(fallbackLabel),
                "CustomId must be a number."
            );
            const genericLabel = harness.addInput({ dataset: { type: "uint8" }, value: "-1" });
            assert.equal(
                harness.context.window.inputLimits.validate(genericLabel),
                "Value must be between 0 and 255."
            );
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

const { describe, it } = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

const appRoot = path.join(__dirname, "..");

class MockElement {
    constructor(tagName = "div", className = "") {
        this.tagName = tagName.toUpperCase();
        this.className = className;
        this.classList = {
            values: new Set(className.split(/\s+/).filter(Boolean)),
            add: value => this.classList.values.add(value),
            remove: value => this.classList.values.delete(value),
            contains: value => this.classList.values.has(value)
        };
        this.listeners = new Map();
        this.children = [];
        this.style = {};
        this.dataset = {};
        this.disabled = false;
        this.checked = false;
        this.textContent = "";
        this.value = "";
        this.scrollTop = 0;
        this.clientHeight = 0;
        this.scrollHeight = 0;
        this.removed = false;
    }

    addEventListener(type, callback, options = {}) {
        const callbacks = this.listeners.get(type) || [];
        callbacks.push({ callback, once: options.once });
        this.listeners.set(type, callbacks);
    }

    removeEventListener(type, callback) {
        this.listeners.set(type, (this.listeners.get(type) || [])
            .filter(listener => listener.callback !== callback));
    }

    dispatchEvent(event) {
        const callbacks = [...(this.listeners.get(event.type) || [])];
        callbacks.forEach(listener => {
            listener.callback(event);
            if (listener.once) this.removeEventListener(event.type, listener.callback);
        });
    }

    append(child) {
        this.children.push(child);
        child.parentElement = this;
    }

    prepend(child) {
        this.children.unshift(child);
        child.parentElement = this;
    }

    remove() {
        this.removed = true;
    }

    focus() {
        this.ownerDocument.activeElement = this;
    }

    setAttribute() {}
    replaceChildren() { this.children = []; }
    querySelector() { return null; }
    querySelectorAll() { return []; }
}

function createErrorHarness() {
    const modal = new MockElement("div");
    const message = new MockElement("p");
    const close = new MockElement("span");
    const listeners = new Map();
    const document = {
        getElementById: id => id === "errorModal" ? modal : id === "errorMessage" ? message : null,
        querySelector: selector => selector === "#errorModal .close" ? close : null,
        addEventListener: (type, callback) => listeners.set(type, callback),
        dispatchEvent: event => listeners.get(event.type)?.(event)
    };
    const window = {
        addEventListener: (type, callback) => listeners.set(`window:${type}`, callback),
        dispatchEvent: event => listeners.get(`window:${event.type}`)?.(event),
        showError: undefined
    };
    const context = { document, window, console };
    const sourcePath = path.join(appRoot, "Components", "errorHandler.js");
    const source = fs.readFileSync(sourcePath, "utf8");
    vm.runInNewContext(source, context, { filename: sourcePath });
    return { modal, message, close, window };
}

function loadHome(harness) {
    const sourcePath = path.join(appRoot, "Components", "home.js");
    const source = fs.readFileSync(sourcePath, "utf8");
    const context = { ...harness, console };
    vm.runInNewContext(
        `${source}\nglobalThis.testHooks = { refreshBackendStatus, sendUpdate };`,
        context,
        { filename: sourcePath }
    );
    return context.testHooks;
}

function createDisclaimerHarness(api) {
    const root = new MockElement("html", "disclaimer-pending");
    const body = new MockElement("body");
    const listeners = new Map();
    const document = {
        documentElement: root,
        body,
        activeElement: null,
        createElement: tag => new MockElement(tag),
        createTextNode: text => {
            const node = new MockElement("#text");
            node.textContent = text;
            return node;
        },
        addEventListener: (type, callback, options) => listeners.set(type, { callback, options }),
        dispatchEvent: event => listeners.get(event.type)?.callback(event)
    };

    const originalAppend = body.append.bind(body);
    body.append = element => {
        element.ownerDocument = document;
        const elements = new Map([
            [".disclaimer-dialog", new MockElement("section", "disclaimer-dialog")],
            [".disclaimer-scroll", new MockElement("div", "disclaimer-scroll")],
            [".disclaimer-content", new MockElement("div", "disclaimer-content")],
            [".disclaimer-checkbox", new MockElement("input", "disclaimer-checkbox")],
            [".disclaimer-accept", new MockElement("button", "disclaimer-accept")],
            [".disclaimer-decline", new MockElement("button", "disclaimer-decline")],
            [".disclaimer-status", new MockElement("p", "disclaimer-status")],
            [".disclaimer-actions", new MockElement("footer", "disclaimer-actions")]
        ]);
        const backdrop = element;
        elements.get(".disclaimer-checkbox").disabled = true;
        elements.get(".disclaimer-accept").disabled = true;
        backdrop.querySelector = selector => elements.get(selector) || null;
        backdrop.querySelectorAll = selector => selector.startsWith("button") || selector.startsWith("input")
            ? [...elements.values()].filter(child => (child.tagName === "BUTTON" || child.tagName === "INPUT") && !child.disabled)
            : [];
        elements.get(".disclaimer-dialog").closest = () => backdrop;
        elements.get(".disclaimer-dialog").querySelector = selector => elements.get(selector) || null;
        elements.get(".disclaimer-scroll").clientHeight = 100;
        elements.get(".disclaimer-scroll").scrollHeight = 200;
        elements.get(".disclaimer-scroll").focus = () => { document.activeElement = elements.get(".disclaimer-scroll"); };
        backdrop.querySelector(".disclaimer-scroll").ownerDocument = document;
        backdrop.querySelector(".disclaimer-checkbox").ownerDocument = document;
        backdrop.querySelector(".disclaimer-accept").ownerDocument = document;
        backdrop.querySelector(".disclaimer-decline").ownerDocument = document;
        const actions = backdrop.querySelector(".disclaimer-actions");
        actions.ownerDocument = document;
        actions.prepend = child => {
            elements.set(`.${child.className}`, child);
            child.parentElement = actions;
        };
        originalAppend(backdrop);
        body.dialog = elements;
    };

    const context = { window: { backendAPI: api }, document, console };
    const sourcePath = path.join(appRoot, "Components", "disclaimerGate.js");
    const source = fs.readFileSync(sourcePath, "utf8");
    vm.runInNewContext(source, context, { filename: sourcePath });
    return { context, document, root, body };
}

async function initializeDisclaimer(harness) {
    harness.document.dispatchEvent({ type: "DOMContentLoaded" });
    await new Promise(resolve => setImmediate(resolve));
    return harness.body.dialog;
}

describe("shared error and backend behaviors", () => {
    it("does not show the error dialog for successful controller data", async () => {
        const errors = [];
        const fields = [];
        const harness = {
            window: { backendAPI: { async populateAll() { return { HomePageValues: {} }; } } },
            document: { querySelectorAll: () => fields, addEventListener: () => {} },
            showError: message => errors.push(message),
            restoreCachedConfiguration: async () => {},
            seedUncachedSettings: async () => {},
            isConfigurationSettingCached: () => true
        };
        const hooks = loadHome(harness);
        await hooks.refreshBackendStatus();
        assert.deepEqual(errors, []);
    });

    it("shows an error for missing and ERROR controller responses", async () => {
        for (const response of [null, { ERROR: "Controller offline" }]) {
            const errors = [];
            const harness = {
                window: { backendAPI: { async populateAll() { return response; } } },
                document: { querySelectorAll: () => [], addEventListener: () => {} },
                showError: message => errors.push(message),
                restoreCachedConfiguration: async () => {},
                seedUncachedSettings: async () => {},
                isConfigurationSettingCached: () => true
            };
            const hooks = loadHome(harness);
            await hooks.refreshBackendStatus();
            assert.equal(errors.length, 1);
            assert.equal(errors[0], response?.ERROR);
        }
    });

    it("closes the error dialog from its button and backdrop click", () => {
        const harness = createErrorHarness();
        harness.window.showError("Connection failed");
        assert.equal(harness.modal.style.display, "flex");
        assert.equal(harness.message.textContent, "Connection failed");
        harness.close.onclick();
        assert.equal(harness.modal.style.display, "none");
        harness.window.showError("Connection failed again");
        harness.window.dispatchEvent({ type: "click", target: harness.modal });
        assert.equal(harness.modal.style.display, "none");
    });
});

describe("shared navigation and external-link contracts", () => {
    it("keeps navigation links on the expected local pages", () => {
        const expected = ["index.html", "setupAndPort.html", "powerBattery.html", "motors.html",
            "receiver.html", "loadAndSave.html", "log.html"];
        for (const file of fs.readdirSync(path.join(appRoot, "HTML")).filter(file => file.endsWith(".html"))) {
            const html = fs.readFileSync(path.join(appRoot, "HTML", file), "utf8");
            const links = [...html.matchAll(/<nav[\s\S]*?<\/nav>/gi)].flatMap(nav =>
                [...nav[0].replace(/<!--[\s\S]*?-->/g, "").matchAll(/href="([^"]+)"/g)]
                    .map(match => match[1]));
            assert.deepEqual([...new Set(links)], expected.filter(page => links.includes(page)),
                `${file} contains an unexpected navigation destination`);
        }
    });

    it("keeps external links on the expected destinations and opens them in new tabs", () => {
        const index = fs.readFileSync(path.join(appRoot, "HTML", "index.html"), "utf8");
        for (const destination of [
            "https://gracefinger.github.io/OSCAR_Documentation.github.io/",
            "https://sddec26-05.sd.ece.iastate.edu/",
            "https://github.com/gracefinger/OSCAR/blob/main/DISCLAIMER.md"
        ]) {
            const link = index.match(new RegExp(`<a href="${destination.replace(/[.*+?^${}()|[\]\\]/g, "\\$&")}"[^>]*>`));
            assert.ok(link && /target="_blank"/.test(link[0]), destination);
        }
    });
});

describe("disclaimer gate", () => {
    it("blocks first launch, requires reading and agreement, then persists acceptance", async () => {
        let accepted = false;
        const api = {
            async getDisclaimerAccepted() { return accepted; },
            async getDisclaimerText() { return "# Disclaimer"; },
            async acceptDisclaimer() { accepted = true; }
        };
        const first = createDisclaimerHarness(api);
        const controls = await initializeDisclaimer(first);
        assert.ok(first.body.children.length === 1);
        assert.equal(controls.get(".disclaimer-accept").disabled, true);
        controls.get(".disclaimer-scroll").scrollTop = 100;
        controls.get(".disclaimer-scroll").dispatchEvent({ type: "scroll" });
        assert.equal(controls.get(".disclaimer-checkbox").disabled, false);
        controls.get(".disclaimer-checkbox").checked = true;
        controls.get(".disclaimer-checkbox").dispatchEvent({ type: "change" });
        controls.get(".disclaimer-accept").dispatchEvent({ type: "click" });
        await new Promise(resolve => setImmediate(resolve));
        assert.equal(accepted, true);
        assert.equal(first.body.children[0].removed, true);

        const second = createDisclaimerHarness(api);
        await initializeDisclaimer(second);
        assert.equal(second.body.children.length, 0);
    });

    it("does not allow early acceptance and handles decline, save failure, and load retry", async () => {
        let resolveLoad;
        let attempts = 0;
        let declined = false;
        const api = {
            async getDisclaimerAccepted() { return false; },
            async getDisclaimerText() {
                attempts++;
                if (attempts === 1) throw new Error("read failed");
                return "Disclaimer";
            },
            async acceptDisclaimer() { throw new Error("save failed"); },
            async declineDisclaimer() { declined = true; }
        };
        const harness = createDisclaimerHarness(api);
        const controls = await initializeDisclaimer(harness);
        const accept = controls.get(".disclaimer-accept");
        const checkbox = controls.get(".disclaimer-checkbox");
        assert.equal(accept.disabled, true);
        checkbox.checked = true;
        checkbox.dispatchEvent({ type: "change" });
        assert.equal(accept.disabled, true);
        controls.get(".disclaimer-retry").dispatchEvent({ type: "click" });
        await new Promise(resolve => setImmediate(resolve));
        assert.equal(attempts, 2);
        controls.get(".disclaimer-scroll").scrollTop = 100;
        controls.get(".disclaimer-scroll").dispatchEvent({ type: "scroll" });
        checkbox.checked = true;
        checkbox.dispatchEvent({ type: "change" });
        assert.equal(accept.disabled, false);
        accept.dispatchEvent({ type: "click" });
        await new Promise(resolve => setImmediate(resolve));
        assert.match(controls.get(".disclaimer-status").textContent, /save failed/);
        controls.get(".disclaimer-decline").dispatchEvent({ type: "click" });
        await new Promise(resolve => setImmediate(resolve));
        assert.equal(declined, true);
        void resolveLoad;
    });
});

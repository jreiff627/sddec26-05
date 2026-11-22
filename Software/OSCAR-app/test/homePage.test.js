const { describe, it } = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

const appRoot = path.join(__dirname, "..");

class MockElement {
    constructor({ tagName = "div", type = "", dataset = {}, className = "" } = {}) {
        this.tagName = tagName.toUpperCase();
        this.type = type;
        this.dataset = { ...dataset };
        this.classList = {
            values: new Set(className.split(/\s+/).filter(Boolean)),
            add: value => this.classList.values.add(value),
            remove: value => this.classList.values.delete(value),
            contains: value => this.classList.values.has(value)
        };
        this.listeners = new Map();
        this.value = "";
        this.checked = false;
        this.textContent = "";
    }

    addEventListener(type, callback) {
        const callbacks = this.listeners.get(type) || [];
        callbacks.push(callback);
        this.listeners.set(type, callbacks);
    }

    dispatch(type, event = {}) {
        for (const callback of this.listeners.get(type) || []) {
            callback({ type, target: this, ...event });
        }
    }
}

function createHomeHarness({ connection = { Connected: true }, homePageValues = {} } = {}) {
    const fields = [
        new MockElement({
            tagName: "span",
            dataset: { setting: "FirmwareVersion" }
        }),
        new MockElement({
            tagName: "span",
            dataset: { setting: "softwareVersion" }
        }),
        new MockElement({
            tagName: "input",
            type: "text",
            dataset: { setting: "PilotName", group: "config", cmd: "SetPilotName" }
        }),
        new MockElement({
            tagName: "input",
            type: "text",
            dataset: { setting: "DroneName", group: "config", cmd: "SetDroneName" }
        })
    ];
    fields[0].textContent = "--";
    fields[1].textContent = "2.20";

    const slides = Array.from({ length: 3 }, () => new MockElement({ className: "carousel-slide" }));
    const indicators = Array.from({ length: 3 }, () => new MockElement({ className: "indicator" }));
    indicators.forEach((indicator, index) => {
        indicator.dataset.slide = String(index);
    });
    slides[0].classList.add("active");
    indicators[0].classList.add("active");

    const previous = new MockElement({ className: "carousel-btn prev" });
    const next = new MockElement({ className: "carousel-btn next" });
    const listeners = new Map();
    const calls = [];
    const document = {
        querySelectorAll(selector) {
            if (selector === "[data-setting]") return fields;
            if (selector === ".carousel-slide") return slides;
            if (selector === ".indicator") return indicators;
            return [];
        },
        querySelector(selector) {
            if (selector === ".carousel-btn.prev") return previous;
            if (selector === ".carousel-btn.next") return next;
            return null;
        },
        addEventListener(type, callback) {
            listeners.set(type, callback);
        }
    };
    const backendAPI = {
        async populateAll(command) {
            calls.push(["populateAll", command]);
            return command === "GetConnection" ? connection : { HomePageValues: homePageValues };
        },
        async updateValue(command, value) {
            calls.push(["updateValue", command, value]);
            return { ok: true };
        }
    };
    const context = {
        window: { backendAPI },
        document,
        console,
        restoreCachedConfiguration: async () => { },
        seedUncachedSettings: async () => { },
        isConfigurationSettingCached: () => true,
        showError: message => calls.push(["showError", message])
    };
    const sourcePath = path.join(appRoot, "Components", "home.js");
    const source = fs.readFileSync(sourcePath, "utf8");
    vm.runInNewContext(
        `${source}
        globalThis.homePageTestHooks = {
            refreshBackendStatus,
            sendUpdate,
            moveCarousel,
            currentSlide
        };`,
        context,
        { filename: sourcePath }
    );

    return { calls, context, document, fields, slides, indicators, previous, next, listeners };
}

async function initialize(harness) {
    await harness.listeners.get("DOMContentLoaded")();
    await new Promise(resolve => setImmediate(resolve));
}

describe("home page", () => {
    it("does not show a connection error after a successful GetConnection response", async () => {
        const harness = createHomeHarness({
            homePageValues: { PilotName: "Pilot", DroneName: "Drone", FirmwareVersion: 1.2 }
        });
        await initialize(harness);

        assert.ok(harness.calls.some(call => call[0] === "populateAll" && call[1] === "GetConnection"));
        assert.equal(harness.calls.some(call => call[0] === "showError"), false);
    });

    it("uses the current error handling for missing or erroneous home-page responses", async () => {
        for (const response of [null, { ERROR: "Controller offline" }]) {
            const harness = createHomeHarness();
            harness.context.window.backendAPI.populateAll = async command =>
                command === "GetHomePageData" ? response : { Connected: true };

            await harness.context.homePageTestHooks.refreshBackendStatus();

            const error = harness.calls.find(call => call[0] === "showError");
            assert.ok(error);
            assert.equal(error[1], response?.ERROR);
        }
    });

    it("populates pilot name, drone nickname, and firmware version", async () => {
        const harness = createHomeHarness({
            homePageValues: { PilotName: "Grac", DroneName: "OSCAR", FirmwareVersion: 3.1 }
        });
        await harness.context.homePageTestHooks.refreshBackendStatus();

        assert.equal(harness.fields[2].value, "Grac");
        assert.equal(harness.fields[3].value, "OSCAR");
        assert.equal(harness.fields[0].textContent, "3.10");
    });

    it("formats firmware to two decimals and preserves the placeholder when absent", async () => {
        const formatted = createHomeHarness({ homePageValues: { FirmwareVersion: 3 } });
        await formatted.context.homePageTestHooks.refreshBackendStatus();
        assert.equal(formatted.fields[0].textContent, "3.00");

        const missing = createHomeHarness();
        await missing.context.homePageTestHooks.refreshBackendStatus();
        assert.equal(missing.fields[0].textContent, "--");
    });

    it("displays software version 3.00", () => {
        const html = fs.readFileSync(path.join(appRoot, "HTML", "index.html"), "utf8");
        assert.match(html, /data-setting="softwareVersion">3\.00<\/span>/);
    });

    it("sends changed pilot and drone names with their commands, but skips unchanged values", async () => {
        const harness = createHomeHarness();
        await harness.context.homePageTestHooks.refreshBackendStatus();

        harness.fields[2].value = "New Pilot";
        await harness.context.homePageTestHooks.sendUpdate(harness.fields[2]);
        harness.fields[3].value = "New Drone";
        await harness.context.homePageTestHooks.sendUpdate(harness.fields[3]);
        await harness.context.homePageTestHooks.sendUpdate(harness.fields[3]);

        assert.deepEqual(
            harness.calls.filter(call => call[0] === "updateValue"),
            [
                ["updateValue", "SetPilotName", "New Pilot"],
                ["updateValue", "SetDroneName", "New Drone"]
            ]
        );
    });

    it("keeps the expected external and navigation links", () => {
        const html = fs.readFileSync(path.join(appRoot, "HTML", "index.html"), "utf8");
        const nav = html.match(/<nav[\s\S]*?<\/nav>/i)[0].replace(/<!--[\s\S]*?-->/g, "");
        assert.deepEqual(
            [
                ...nav.matchAll(/<a href="([^"]+)"[^>]*>/g),
                ...html.matchAll(/<div class="cta-buttons">[\s\S]*?<\/div>/g)
                    .flatMap(section => [...section[0].matchAll(/<a href="([^"]+)"[^>]*>/g)])
            ].map(match => match[1]),
            [
                "index.html", "setupAndPort.html", "powerBattery.html", "motors.html",
                "receiver.html", "loadAndSave.html", "log.html",
                "https://gracefinger.github.io/OSCAR_Documentation.github.io/",
                "https://sddec26-05.sd.ece.iastate.edu/",
                "https://github.com/gracefinger/OSCAR/blob/main/DISCLAIMER.md"
            ]
        );
    });

    it("advances, wraps, and selects carousel slides", () => {
        const harness = createHomeHarness();
        harness.context.homePageTestHooks.moveCarousel(1);
        assert.equal(harness.slides[1].classList.contains("active"), true);
        harness.context.homePageTestHooks.moveCarousel(-1);
        assert.equal(harness.slides[0].classList.contains("active"), true);
        harness.context.homePageTestHooks.moveCarousel(-1);
        assert.equal(harness.slides[2].classList.contains("active"), true);
        harness.context.homePageTestHooks.currentSlide(1);
        assert.equal(harness.indicators[1].classList.contains("active"), true);
    });

    it("wires carousel next, previous, and indicator controls", async () => {
        const harness = createHomeHarness();
        await initialize(harness);
        harness.next.dispatch("click");
        assert.equal(harness.slides[1].classList.contains("active"), true);
        harness.previous.dispatch("click");
        assert.equal(harness.slides[0].classList.contains("active"), true);
        harness.indicators[2].dispatch("click");
        assert.equal(harness.slides[2].classList.contains("active"), true);
    });
});

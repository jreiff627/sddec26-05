const { after, before, describe, it } = require("node:test");
const assert = require("node:assert/strict");
const { EventEmitter } = require("node:events");
const Module = require("node:module");
const path = require("node:path");

function requireWithMocks(modulePath, mocks) {
    const resolvedPath = require.resolve(modulePath);
    const originalLoad = Module._load;
    Module._load = function (request, parent, isMain) {
        if (Object.prototype.hasOwnProperty.call(mocks, request)) return mocks[request];
        return originalLoad.call(this, request, parent, isMain);
    };
    delete require.cache[resolvedPath];

    try {
        return require(resolvedPath);
    } finally {
        Module._load = originalLoad;
        delete require.cache[resolvedPath];
    }
}

describe("preload backend API", () => {
    let backendAPI;
    let invocations;
    let listeners;
    let removals;

    before(() => {
        invocations = [];
        listeners = [];
        removals = [];

        const contextBridge = {
            exposeInMainWorld(name, api) {
                assert.equal(name, "backendAPI");
                backendAPI = api;
            }
        };
        const ipcRenderer = {
            invoke(...args) {
                invocations.push(args);
                return Promise.resolve(args);
            },
            on(...args) {
                listeners.push(args);
            },
            removeAllListeners(channel) {
                removals.push(channel);
            }
        };

        requireWithMocks("../Components/preload", {
            electron: { contextBridge, ipcRenderer }
        });
    });

    it("routes backend API calls through their expected IPC channels", async () => {
        const calls = [
            ["getDisclaimerAccepted", []],
            ["acceptDisclaimer", []],
            ["declineDisclaimer", []],
            ["getDisclaimerText", []],
            ["cacheConfiguration", [{ config: { PilotName: "Test" } }, {}]],
            ["getCachedConfiguration", []],
            ["getConfigurationSourceHtml", []],
            ["populateAll", ["GetHomePageData"]],
            ["updateValue", ["SetPilotName", "Test"]],
            ["startStreaming", ["StartStreaming"]],
            ["stopStreaming", []],
            ["getLogHistory", []],
            ["saveConfiguration", [{ formatVersion: 1 }]],
            ["saveLogFile", [{ content: "log", defaultFileName: "test.log" }]]
        ];

        for (const [method, args] of calls) {
            await backendAPI[method](...args);
        }

        assert.deepEqual(invocations, calls.map(([method, args]) => [
            method === "saveLogFile" ? "save-log-file" : method,
            ...args
        ]));
    });

    it("forwards stream and log events and removes their listeners", () => {
        const streamCallback = () => {};
        const logCallback = () => {};

        backendAPI.onStreamData(streamCallback);
        backendAPI.onLogData(logCallback);
        backendAPI.offStreamData();
        backendAPI.offLogData();

        assert.deepEqual(listeners.map(([channel]) => channel), ["streamData", "logData"]);
        assert.deepEqual(removals, ["streamData", "logData"]);
    });
});

describe("addon worker message boundary", () => {
    function loadWorker(addon) {
        const parentPort = new EventEmitter();
        const messages = [];
        parentPort.postMessage = message => messages.push(message);
        requireWithMocks("../Components/addonWorker", {
            worker_threads: { workerData: { addonPath: "fake-addon" }, parentPort },
            "fake-addon": addon
        });
        return { parentPort, messages };
    }

    it("calls the addon and parses JSON string responses", () => {
        const addon = {
            populateAll(command) {
                assert.equal(command, "GetHomePageData");
                return '{"Connected":true}';
            }
        };
        const { parentPort, messages } = loadWorker(addon);

        parentPort.emit("message", {
            id: 7,
            method: "populateAll",
            args: ["GetHomePageData"]
        });

        assert.deepEqual(JSON.parse(JSON.stringify(messages)), [
            { id: 7, result: { Connected: true } }
        ]);
    });

    it("passes through non-string results and converts addon errors to null results", () => {
        const { parentPort, messages } = loadWorker({
            startStreaming: () => true,
            fail: () => {
                throw new Error("addon failure");
            }
        });

        parentPort.emit("message", { id: 8, method: "startStreaming", args: [] });
        parentPort.emit("message", { id: 9, method: "fail", args: [] });

        assert.deepEqual(JSON.parse(JSON.stringify(messages)), [
            { id: 8, result: true },
            { id: 9, result: null }
        ]);
    });

    it("returns null for an empty string response", () => {
        const { parentPort, messages } = loadWorker({ getNextLogPacket: () => "" });

        parentPort.emit("message", { id: 10, method: "getNextLogPacket", args: [] });

        assert.deepEqual(JSON.parse(JSON.stringify(messages)), [{ id: 10, result: null }]);
    });
});

describe("main-process IPC handlers", () => {
    let handlers;
    let workers;
    let restoreModuleLoad;

    before(() => {
        handlers = new Map();
        workers = [];

        class MockWorker extends EventEmitter {
            constructor(file, options) {
                super();
                this.file = file;
                this.options = options;
                this.sentMessages = [];
                workers.push(this);
            }

            postMessage(message) {
                this.sentMessages.push(message);
            }
        }

        const electron = {
            app: {
                isPackaged: false,
                getPath: () => path.join(__dirname, "mock-user-data"),
                quit() {},
                on() {},
                whenReady: () => new Promise(() => {})
            },
            BrowserWindow: class {},
            dialog: {},
            ipcMain: {
                handle(channel, handler) {
                    handlers.set(channel, handler);
                }
            }
        };
        const originalLoad = Module._load;
        Module._load = function (request, parent, isMain) {
            if (request === "electron") return electron;
            if (request === "worker_threads") return { Worker: MockWorker };
            return originalLoad.call(this, request, parent, isMain);
        };
        restoreModuleLoad = () => {
            Module._load = originalLoad;
            delete require.cache[require.resolve("../Components/main")];
        };

        require("../Components/main");
    });

    after(() => {
        restoreModuleLoad();
    });

    it("caches only valid known configuration values and returns a snapshot", () => {
        const cache = handlers.get("cacheConfiguration");
        const getCache = handlers.get("getCachedConfiguration");

        assert.equal(cache(null, null), false);
        assert.equal(cache(null, {
            config: {
                PilotName: "Ada",
                "invalid-key": "ignored",
                ObjectValue: {}
            },
            receiver: {
                StickMin: "-100",
                StickCenter: "0",
                StickMax: "100"
            },
            unknown: { Setting: "ignored" }
        }, {
            config: { PilotName: "Pilot", Bad_Label: 42 },
            receiver: { StickMin: "Minimum" }
        }), true);

        const snapshot = getCache();
        assert.equal(snapshot.config.PilotName, "Ada");
        assert.deepEqual({ ...snapshot.receiver }, {
            StickMin: "-100",
            StickCenter: "0",
            StickMax: "100"
        });
        assert.equal(snapshot.config["invalid-key"], undefined);
        assert.equal(snapshot.config.ObjectValue, undefined);
        assert.equal(snapshot.displayLabels.config.PilotName, "Pilot");
        assert.equal(snapshot.displayLabels.receiver.StickMin, "Minimum");

        snapshot.config.PilotName = "Changed snapshot";
        assert.equal(getCache().config.PilotName, "Ada");
    });

    it("provides Receiver settings markup for configuration imports", async () => {
        const sourcePages = await handlers.get("getConfigurationSourceHtml")();

        assert.equal(typeof sourcePages["receiver.html"], "string");
        assert.match(sourcePages["receiver.html"], /data-setting="StickMin"[^>]*data-group="receiver"/);
    });

    it("forwards renderer requests to the worker and resolves the matching response", async () => {
        const response = handlers.get("populateAll")(null, "GetHomePageData");
        const worker = workers[0];
        const [request] = worker.sentMessages;

        assert.equal(request.method, "populateAll");
        assert.deepEqual(request.args, ["GetHomePageData"]);
        worker.emit("message", { id: request.id, result: { Connected: true } });

        assert.deepEqual(await response, { Connected: true });
    });

    it("resolves in-flight worker requests with an explicit error response", async () => {
        const response = handlers.get("updateValue")(null, "SetPilotName", "Ada");
        const worker = workers[workers.length - 1];
        const request = worker.sentMessages[worker.sentMessages.length - 1];

        worker.emit("error", new Error("worker unavailable"));

        assert.deepEqual(await response, { ERROR: "worker unavailable" });
        assert.deepEqual(request.args, ["SetPilotName", "Ada"]);
    });
});

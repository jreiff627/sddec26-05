/**
 * main.js - Electron Main Process
 *
 * This is the entry point for the Electron application. It is responsible for:
 *
 * 1. Creating and managing the application window (BrowserWindow)
 *
 * 2. Loading the native C addon (serial_addon.node) which handles USB/serial
 *    communication with the drone hardware via libserialport.
 *
 * 3. Managing a persistent Worker Thread (addonWorker.js) that runs the blocking
 *    C addon calls in isolation. This is critical because the C serial calls are
 *    synchronous and would freeze the UI if run directly in the main process.
 *    By keeping one persistent worker alive for the entire session, the C-side
 *    variables (verified_port, port_verified) stay in memory across calls, meaning
 *    the COM port handshake only happens once.
 *
 * 4. Handling IPC requests from the renderer process.
 *    The renderer cannot call the addon directly for security reasons, so
 *    it sends messages via ipcRenderer.invoke(), which are handled here by
 *    ipcMain.handle() and forwarded to the worker thread.
 *
 * Communication flow:
 *    Renderer (UI) -> ipcRenderer.invoke()
 *    -> ipcMain.handle() [here]
 *    -> Worker Thread (addonWorker.js)
 *    -> C Addon (serial_addon.node)
 *    -> USB Hardware
 *    -> back up the chain to the UI
 */


//#region Imports & Path Setup
const { app, BrowserWindow, dialog, ipcMain, session } = require('electron');
const path = require('path');
const { Worker } = require('worker_threads');
const fs = require("fs/promises");

const isDev = !app.isPackaged;

//Get the loaction of the native addon depending on if the app is
//in dev mode or packaged.
const addonPath = isDev
  ? path.join(__dirname, '../build/Release/serial_addon.node')
  : path.join(process.resourcesPath, 'app.asar.unpacked/build/Release/serial_addon.node');

console.log("Addon path:", addonPath);

const workerPath = path.join(__dirname, 'addonWorker.js');
const disclaimerPath = app.isPackaged
  ? path.join(process.resourcesPath, 'DISCLAIMER.md')
  : path.resolve(__dirname, '../../..', 'DISCLAIMER.md');

//To handle app install and uninstalled
const { spawn } = require('child_process');

//#endregion

//#region Squirrel Installer Handling

/**
 * handles lifecycle events (mostly just installing for now - 
 *  will hopefully later implement better update and uninstall
 *  functionalities)
 * Must handle the events at startup
 * @returns 
 */
function handleSquirrelEvent() {
  //If there are no squirrel events, launch app normally
  if (process.argv.length === 1) return false;

  const squirrelEvent = process.argv[1];
  const exeName = path.basename(process.execPath);
  const updateExe = path.resolve(path.dirname(process.execPath), '..', 'Update.exe');

  //Helper to invoke squirrelts update ability
  const spawnUpdate = (args) => {
    try {
      return spawn(updateExe, args, { detached: true });
    } catch (error) {
      console.error("Failed to spawn Update.exe", error);
    }
  };


  switch (squirrelEvent) {
    case '--squirrel-install':
    case '--squirrel-updated':
      //Create a desktop/start menu shortcut after install or update
      spawnUpdate(['--createShortcut', exeName]);
      setTimeout(app.quit, 1000);
      return true;

    case '--squirrel-uninstall':
      spawnUpdate(['--removeShortcut', exeName]);
      try {
        require('fs').rmSync(app.getPath('userData'), { recursive: true, force: true });
      } catch (e) {
        console.error('Failed to clean userData', e);
      }
      setTimeout(app.quit, 1000);
      return true;

    case '--squirrel-obsolete':
      //This version is updating. Quit app
      app.quit();
      return true;
  }

  return false;
}

//Exit early if launch is part of install/uninstall 
if (handleSquirrelEvent()) {
  return;
}

//#endregion

//#region Addon Worker Thread
let addonWorker = null;
//requestID
let pendingRequests = new Map();
//Increasing ID for request/response matching
let requestId = 0;

/**
 * Creates an addon worker if it does not exist yet. On error
 *  resets the worker so it will be recreated on next call
 * @returns addon worker
 */
function getWorker() {
  if (addonWorker) return addonWorker;

  addonWorker = new Worker(workerPath, {
    workerData: { addonPath }
  });

  addonWorker.on('message', ({ id, result }) => {
    const resolve = pendingRequests.get(id);
    if (resolve) {
      resolve(result);
      pendingRequests.delete(id);
    }
  });

  addonWorker.on('error', (err) => {
    console.error("Worker error:", err);
    //Fail all in-flight requests so callers do not hang
    for (const [id, resolve] of pendingRequests) {
      resolve({ ERROR: err.message });
    }
    pendingRequests.clear();
    //Will be recreated in next runAddonInWorker() call
    addonWorker = null;
  });

  return addonWorker;
}

/**
 * Sends a method call to the addon worker and returns a promise
 *  to resolve the worker's response
 * @param {string} method - The addon method name to invoke
 * @param {Array} args - args to pass to the addon method
 */
function runAddonInWorker(method, args) {
  return new Promise((resolve) => {
    const id = requestId++;
    pendingRequests.set(id, resolve);
    getWorker().postMessage({ id, method, args });
  });
}

//#endregion


//#region Stream Worker Thread

// Stream worker - dedicated to getNextStreamPacket polling only
let streamWorker = null;

// Separate tracking for stream worker requests
let streamPendingRequests = new Map();

/**
 * Returns a stream worker. Creates it if it does not exist yet
 * The stream worker is terminated/nulled in stopStreaming() so 
 *  this function will recreate it if streaming is restarted
 */
function getStreamWorker() {
  if (streamWorker) return streamWorker;

  streamWorker = new Worker(workerPath, {
    workerData: { addonPath }
  });

  streamWorker.on('message', ({ id, result }) => {
    const resolve = streamPendingRequests.get(id);  // use stream map
    if (resolve) {
      resolve(result);
      streamPendingRequests.delete(id);
    }
  });

  streamWorker.on('error', (err) => {
    console.error("Stream worker error:", err);
    streamWorker = null;
  });

  return streamWorker;
}

/**
 * Sends a method to the stream worker and returns promise to resolve
 *  with the workers response
 * @param {string} method - The addon method name to invoke
 * @param {Array} args - args to pass to the addon method
 */
function runInStreamWorker(method, args) {
  return new Promise((resolve) => {
    const id = requestId++;
    streamPendingRequests.set(id, resolve);  // use stream map
    getStreamWorker().postMessage({ id, method, args });
  });
}

//#endregion

//#region Flight Log Dump

/**
 * Runs one complete flight log dump:
 *   start the stream -> drain packets until the end packet -> stop the stream.
 * Resolves to { packets, status } or { error }. It never throws, so the renderer
 * gets a clean message instead of Electron's "Error invoking remote method..." text.
 */
let flightLogDumpActive = false;
const FLIGHT_LOG_IDLE_TIMEOUT_MS = 15000;   // give up if no packet arrives for this long

ipcMain.handle("dumpFlightLogs", async (event, startCommand) => {
  if (flightLogDumpActive) {
    return { count: 0, status: 0, error: "A flight log request is already in progress." };
  }
  if (streamPollInterval) {
    return { count: 0, status: 0, error: "Another data stream is running. Stop it before requesting flight logs." };
  }

  flightLogDumpActive = true;
  const sender = event.sender;
  let streamStarted = false;
  let count = 0;
  let status = 0;
  let failure = null;

  try {
    await runAddonInWorker("updateValue", ["StopReceiverStreamData", ""]);
    await runAddonInWorker("updateValue", ["StopStreamingQuaternionData", ""]);

    const started = await runAddonInWorker("startStreaming", [startCommand]);
    console.log("[flightLogs] startStreaming returned:", started);
    if (!started || started.ERROR) {
      return { count: 0, status: 0, error: "Could not start the flight log stream. Check that the drone is connected." };
    }
    streamStarted = true;

    const startedAt = Date.now();
    let lastPacketAt = Date.now();

    for (;;) {
      if (Date.now() - startedAt > 60000) { failure = "The flight log dump did not finish within 60 seconds."; break; }

      const raw = await runAddonInWorker("getNextStreamPacket", []);

      if (!raw) {
        if (Date.now() - lastPacketAt > FLIGHT_LOG_IDLE_TIMEOUT_MS) {
          failure = "The drone stopped sending flight logs before the dump finished.";
          break;
        }
        await new Promise((resolve) => setTimeout(resolve, 5));
        continue;
      }
      lastPacketAt = Date.now();

      // The worker may hand back a string or an already-parsed object
      let packet = raw;
      if (typeof raw === "string") {
        try { packet = JSON.parse(raw); } catch { console.log("[flightLogs] bad JSON"); continue; }
      }
      console.log("[flightLogs] packet:", JSON.stringify(packet).slice(0, 120));

      if (packet && packet.done === true) { status = Number(packet.status) || 0; break; }

      count++;
      if (!sender.isDestroyed()) sender.send("flightLogPacket", packet);   // show it right away
    }
  } catch (err) {
    failure = err.message;
  } finally {
    if (streamStarted) await runAddonInWorker("stopStreaming", []);
    flightLogDumpActive = false;
  }

  return { count, status, error: failure };
});

//#endregion

//#region IPC Handlers

const frontendConfiguration = {
  config: Object.create(null),
  motors: Object.create(null),
  battery: Object.create(null),
  receiver: Object.create(null)
};
const frontendConfigurationDisplayLabels = {
  config: Object.create(null),
  motors: Object.create(null),
  battery: Object.create(null),
  receiver: Object.create(null)
};

async function getDisclaimerAccepted() {
  const acceptancePath = path.join(app.getPath('userData'), 'disclaimer-acceptance.json');
  try {
    const savedAcceptance = JSON.parse(await fs.readFile(acceptancePath, 'utf8'));
    return savedAcceptance.accepted === true;
  } catch (error) {
    if (error.code === 'ENOENT') return false;
    throw error;
  }
}

ipcMain.handle('getDisclaimerAccepted', getDisclaimerAccepted);
// ipcMain.handle('getDisclaimerAccepted', async () => false);
ipcMain.handle('acceptDisclaimer', async () => {
  const acceptancePath = path.join(app.getPath('userData'), 'disclaimer-acceptance.json');
  await fs.mkdir(path.dirname(acceptancePath), { recursive: true });
  const temporaryPath = `${acceptancePath}.${process.pid}.tmp`;
  await fs.writeFile(temporaryPath, JSON.stringify({ accepted: true }), 'utf8');
  await fs.rename(temporaryPath, acceptancePath);
  return true;
});
ipcMain.handle('declineDisclaimer', () => {
  app.quit();
});
ipcMain.handle('getDisclaimerText', async () => fs.readFile(disclaimerPath, 'utf8'));

ipcMain.handle('cacheConfiguration', (_event, update, displayLabels) => {
  if (!update || typeof update !== 'object' || Array.isArray(update)) return false;

  const validKeyPattern = /^[A-Za-z0-9_]+$/;
  const validValueTypes = ['string', 'number', 'boolean'];

  for (const [group, values] of Object.entries(update)) {
    if (!Object.prototype.hasOwnProperty.call(frontendConfiguration, group) ||
        !values || typeof values !== 'object' || Array.isArray(values)) continue;

    for (const [key, value] of Object.entries(values)) {
      if (validKeyPattern.test(key) && validValueTypes.includes(typeof value)) {
        frontendConfiguration[group][key] = value;
      }
    }
  }

  if (displayLabels && typeof displayLabels === 'object' && !Array.isArray(displayLabels)) {
    for (const [group, labels] of Object.entries(displayLabels)) {
      if (!Object.prototype.hasOwnProperty.call(frontendConfigurationDisplayLabels, group) ||
          !labels || typeof labels !== 'object' || Array.isArray(labels)) continue;

      for (const [key, label] of Object.entries(labels)) {
        if (validKeyPattern.test(key) && typeof label === 'string') {
          frontendConfigurationDisplayLabels[group][key] = label;
        }
      }
    }
  }

  return true;
});

ipcMain.handle('getCachedConfiguration', () => ({
  config: { ...frontendConfiguration.config },
  motors: { ...frontendConfiguration.motors },
  battery: { ...frontendConfiguration.battery },
  receiver: { ...frontendConfiguration.receiver },
  displayLabels: {
    config: { ...frontendConfigurationDisplayLabels.config },
    motors: { ...frontendConfigurationDisplayLabels.motors },
    battery: { ...frontendConfigurationDisplayLabels.battery },
    receiver: { ...frontendConfigurationDisplayLabels.receiver }
  }
}));

ipcMain.handle('getConfigurationSourceHtml', async () => {
  const sourcePages = ['index.html', 'motors.html', 'powerBattery.html', 'receiver.html'];
  const entries = await Promise.all(sourcePages.map(async (page) => [
    page,
    await fs.readFile(path.join(__dirname, '../HTML', page), 'utf8')
  ]));
  return Object.fromEntries(entries);
});

/**
 * Fetches current page drone values and poopulates UI
 */
ipcMain.handle("populateAll", async (event, command) => {
  return await runAddonInWorker("populateAll", [command]);
});

/**
 * Sends an updated value for a single parameter
 */
ipcMain.handle("updateValue", async (event, command, payload) => {
  return await runAddonInWorker("updateValue", [command, payload]);
});

//Calling streamPollInterval() sets polling = false which will stop the loop
let streamPollInterval = null;
let mainWindow = null; // save a reference when window is created

/**
 * Starts streaming from the drone and begins polling for packets
 * Each packet received is pushed to the rendered via streamData channel
 */
ipcMain.handle("startStreaming", async (event, command) => {
  const result = await runAddonInWorker("startStreaming", [command]);

  //Capture the sender window
  const senderWindow = BrowserWindow.fromWebContents(event.sender);

  let polling = true;

  //Recursive poll. Waits for each packet before scheduling the next
  async function poll() {
    if (!polling) return;
    const packet = await runInStreamWorker("getNextStreamPacket", []);
    if (packet && senderWindow) {
      senderWindow.webContents.send("streamData", packet);
    }

    //~60 fps
    setTimeout(poll, 16);
  }

  // Exposing a stop handle so stopStreaming can cleanly cancel loop
  streamPollInterval = () => { polling = false; };

  poll();
  return result;
});


/**
 * Stops the stream poll loop.
 * terminates the stream worker
 * Send stop command to addon
 */
ipcMain.handle("stopStreaming", async () => {
  //Cancel the poll loop before terminating worker - prevents orpahns
  if (streamPollInterval) {
    streamPollInterval(); // call the stop function
    streamPollInterval = null;
  }

  //terminate the stream worker - will be recreated when streaming triggers again
  if (streamWorker) {
    streamWorker.terminate();
    streamWorker = null;
  }

  return await runAddonInWorker("stopStreaming", []);
});

/**
 * Saves current configuration to a file
 */
ipcMain.handle("saveConfiguration", async (event, configuration) => {
  const { canceled, filePath } = await dialog.showSaveDialog(
    BrowserWindow.fromWebContents(event.sender),
    {
      title: "Save OSCAR Configuration",
      defaultPath: "oscar-configuration.json",
      filters: [{ name: "OSCAR Configuration", extensions: ["json"] }]
    }
  );

  if (canceled || !filePath) return { canceled: true };

  await fs.writeFile(filePath, JSON.stringify(configuration, null, 2), "utf8");
  return { canceled: false, filePath };
});

/**
 * Saves logs to output file
 */
ipcMain.handle("save-log-file", async (event, { content, defaultFileName }) => {
  const win = BrowserWindow.fromWebContents(event.sender);

  const { canceled, filePath } = await dialog.showSaveDialog(win, {
    title: "Save Log",
    defaultPath: defaultFileName,
    filters: [
      { name: "Text Files", extensions: ["txt"] },
      { name: "Log Files",  extensions: ["log"] },
    ],
  });

  if (canceled || !filePath) return { canceled: true };

  await fs.writeFile(filePath, content, "utf8");
  return { canceled: false, filePath };
});

//#endregion

//#region Version Change Cleanup

/**
 * Clears cached/stored web data the first time a new version runs,
 * so stale files from an older release can't affect the new one.
 * Plain files in userData (e.g. disclaimer-acceptance.json) are kept.
 */
async function resetStaleDataOnVersionChange() {
  const stampPath = path.join(app.getPath('userData'), 'last-run-version.json');

  let lastVersion = null;
  try {
    lastVersion = JSON.parse(await fs.readFile(stampPath, 'utf8')).version;
  } catch (_) { /* first run or unreadable: treat as changed */ }

  if (lastVersion === app.getVersion()) return;

  try {
    const ses = session.defaultSession;
    await ses.clearCache();
    await ses.clearCodeCaches({});
    await ses.clearStorageData({
      storages: ['localstorage', 'indexdb', 'serviceworkers', 'cachestorage', 'filesystem']
    });
  } catch (err) {
    console.error('Failed to clear stale data:', err);
  }

  await fs.mkdir(path.dirname(stampPath), { recursive: true });
  await fs.writeFile(stampPath, JSON.stringify({ version: app.getVersion() }), 'utf8');
}

//#endregion

//#region Window Creation

/**
 * This is used by the executable sometimes. So do not remove even though
 * it looks like this is not used. It is
 */
const iconPath = app.isPackaged
  ? path.join(process.resourcesPath, 'images/oscarLogoRounded.ico')
  : path.join(__dirname, '../images/oscarLogoRounded.ico');
/**
 * Creates the main BrowserWindow with strict Content
 *  secutiry policy and context isolation enabled to 
 *  prevent renderer code from accessing Node APIs
 */
function createWindow() {
  mainWindow = new BrowserWindow({
    width: 800,
    height: 600,
    icon: path.join(__dirname, '../images/oscarLogoRounded.ico'),
    webPreferences: {
      preload: path.join(__dirname, 'preload.js'),
      contextIsolation: true, //Isolates renderer from main-process APIs
      nodeIntegration: false, //Rendered cannot require() node modules
      sandbox: false,          //Needed to allow preload scritp access
      backgroundThrottling: false,
    }
  });

  //Apply CSP headers to all responses to restrict resource loading origins
  const { session } = require('electron');
  session.defaultSession.webRequest.onHeadersReceived((details, callback) => {
    callback({
      responseHeaders: {
        ...details.responseHeaders,
        'Content-Security-Policy': [
          "default-src 'self'; script-src 'self' 'unsafe-inline'; style-src 'self' 'unsafe-inline'; img-src 'self' data:; connect-src 'self'"
        ]
      }
    });
  });
  // This opens the webpages in the systems default browser so that the user has
  //full access to the pdfs on our websites
  const { shell } = require('electron');

  mainWindow.webContents.setWindowOpenHandler(({ url }) => {
    shell.openExternal(url);
    return { action: 'deny' };
  });

  mainWindow.loadFile(path.join(__dirname, '../HTML/index.html'));
}


//#endregion

//#region Log Worker Thread

let logWorker = null;
let logPendingRequests = new Map();
let logHistory = [];              // persists across page navigation for the session
const MAX_LOG_HISTORY = 500;

function getLogWorker() {
  if (logWorker) return logWorker;

  logWorker = new Worker(workerPath, {
    workerData: { addonPath }
  });

  logWorker.on('message', ({ id, result }) => {
    const resolve = logPendingRequests.get(id);
    if (resolve) {
      resolve(result);
      logPendingRequests.delete(id);
    }
  });

  logWorker.on('error', (err) => {
    console.error("Log worker error:", err);
    for (const [id, resolve] of logPendingRequests) {
      resolve(null);
    }
    logPendingRequests.clear();
    logWorker = null;
  });

  return logWorker;
}

function runInLogWorker(method, args) {
  return new Promise((resolve) => {
    const id = requestId++;
    logPendingRequests.set(id, resolve);
    getLogWorker().postMessage({ id, method, args });
  });
}

/**
 * Continuously drains the log queue for the entire app session — independent
 * of whether the user is on the Error Logging page. Polled less aggressively
 * than the stream (logs are low-frequency).
 */
// let logPollFailures = 0;

async function pollLogs() {
  try {
    for (let i = 0; i < 200; i++) {
      const packet = await runInLogWorker("getNextLogPacket", []);
      if (!packet) break;
      logHistory.push(packet);
      if (logHistory.length > MAX_LOG_HISTORY) logHistory.shift();
      if (mainWindow) mainWindow.webContents.send("logData", packet);
    }
  } catch (err) {
    console.error("pollLogs error:", err);
  } finally {
    setTimeout(pollLogs, 100);
  }
}

ipcMain.handle("getLogHistory", () => {
  return logHistory;
});

//#endregion


//#region App Lifecycle


app.whenReady().then(async () => {
  // Inject DLL directory into PATH so libserialport can be found
  process.env.PATH = path.dirname(addonPath) + ';' + process.env.PATH;


  await resetStaleDataOnVersionChange();

  //Pre-warn the worker so the COM port handshake happens at startup
  try {
    getWorker();
  } catch (err) {
    console.error("Failed to start worker:", err);
  }

  createWindow();
  pollLogs();  //Begin continuous log pulling

  //Only applies to macOS - backend will not work on MacOS but leaving 
  //this here as a precaution. Re-creates the window when the dock icon
  //is clickec and no windows are open
  app.on('activate', () => {
    if (BrowserWindow.getAllWindows().length === 0) createWindow();
  });
});


//Quit the app when all windows are closed, except macOS because they
//conventionally leave apps active until explicitly quit for some reason
//Should not run app on macOS as backend is only functional on windows
app.on('window-all-closed', () => {
  if (process.platform !== 'darwin') app.quit();
});

//#endregion
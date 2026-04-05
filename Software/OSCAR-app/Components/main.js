/*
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
const { app, BrowserWindow, ipcMain } = require('electron');
const path = require('path');
const { Worker } = require('worker_threads');

const isDev = !app.isPackaged;

//Updated so it will work after the app is installed
const addonPath = isDev
  ? path.join(__dirname, '../build/Release/serial_addon.node')
  : path.join(process.resourcesPath, 'app.asar.unpacked/build/Release/serial_addon.node');

  console.log("Addon path:", addonPath);

const workerPath = path.join(__dirname, 'addonWorker.js');

//To handle app install and uninstalled
const { spawn } = require('child_process');

function handleSquirrelEvent() {
  if (process.argv.length === 1) return false;

  const squirrelEvent = process.argv[1];
  const exeName = path.basename(process.execPath);
  const updateExe = path.resolve(path.dirname(process.execPath), '..', 'Update.exe');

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
      spawnUpdate(['--createShortcut', exeName]);
      setTimeout(app.quit, 1000);
      return true;

    case '--squirrel-uninstall':
      spawnUpdate(['--removeShortcut', exeName]);
      setTimeout(app.quit, 1000);
      return true;

    case '--squirrel-obsolete':
      app.quit();
      return true;
  }

  return false;
}

if (handleSquirrelEvent()) {
  return;
}

let addonWorker = null;
let pendingRequests = new Map();
let requestId = 0;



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
    for (const [id, resolve] of pendingRequests) {
      resolve({ error: err.message });
    }
    pendingRequests.clear();
    addonWorker = null;
  });

  return addonWorker;
}

function runAddonInWorker(method, args) {
  return new Promise((resolve) => {
    const id = requestId++;
    pendingRequests.set(id, resolve);
    getWorker().postMessage({ id, method, args });
  });
}

ipcMain.handle("populateAll", async (event, command) => {
  return await runAddonInWorker("populateAll", [command]);
});

ipcMain.handle("updateValue", async (event, command, payload) => {
  return await runAddonInWorker("updateValue", [command, payload]);
});

ipcMain.handle("startStreaming", async (event, command) => {
  return await runAddonInWorker("startStreaming", [command]);
});

ipcMain.handle("stopStreaming", async () => {
  return await runAddonInWorker("stopStreaming", []);
})

function createWindow() {
  const win = new BrowserWindow({
    width: 800,
    height: 600,
    webPreferences: {
      preload: path.join(__dirname, 'preload.js'),
      contextIsolation: true,
      nodeIntegration: false,
      sandbox: false
    }
  });

  win.loadFile(path.join(__dirname, '../HTML/index.html'));
}

app.whenReady().then(() => {
  // Inject DLL directory into PATH so libserialport can be found
  process.env.PATH = path.dirname(addonPath) + ';' + process.env.PATH;
  
  try {
    getWorker();
  } catch (err) {
    console.error("Failed to start worker:", err);
  }
  
  createWindow();
  app.on('activate', () => {
    if (BrowserWindow.getAllWindows().length === 0) createWindow();
  });
});

app.on('window-all-closed', () => {
  if (process.platform !== 'darwin') app.quit();
});
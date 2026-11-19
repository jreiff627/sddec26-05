/**
 * preload.js - Electron Preload Script
 *
 * This script runs in a privileged context between the main process and the
 * renderer process (the UI). It is the only place where Node.js APIs are
 * available alongside the browser environment.
 *
 * Its sole responsibility is to expose a safe, limited API to the renderer
 * via contextBridge.exposeInMainWorld(). This means the renderer can call
 * backend functions without ever having direct access to Node.js or the
 * native addon, which is important for security (contextIsolation: true).
 *
 * The exposed "backendAPI" object contains:
 *    - populateAll(command):         Requests a full set of values from the
 *                                    hardware for a given page/command.
 *
 *    - updateValue(command, payload): Sends a single updated value to the
 *                                    hardware.
 *
 * Both functions use ipcRenderer.invoke() which sends a message to main.js
 * and returns a Promise that resolves when main.js responds. This means
 * the UI can await these calls without ever blocking.
 */
const { contextBridge, ipcRenderer } = require("electron");

contextBridge.exposeInMainWorld("backendAPI", {
  getDisclaimerAccepted: () => ipcRenderer.invoke("getDisclaimerAccepted"),
  acceptDisclaimer: () => ipcRenderer.invoke("acceptDisclaimer"),
  declineDisclaimer: () => ipcRenderer.invoke("declineDisclaimer"),
  getDisclaimerText: () => ipcRenderer.invoke("getDisclaimerText"),
  cacheConfiguration: (settings, displayLabels) => {
    return ipcRenderer.invoke("cacheConfiguration", settings, displayLabels);
  },
  getCachedConfiguration: () => {
    return ipcRenderer.invoke("getCachedConfiguration");
  },
  getConfigurationSourceHtml: () => {
    return ipcRenderer.invoke("getConfigurationSourceHtml");
  },
  populateAll: (command) => {
    return ipcRenderer.invoke("populateAll", command);
  },
  updateValue: (command, payload) => {
    return ipcRenderer.invoke("updateValue", command, payload);
  },
  startStreaming: (command) => {
    return ipcRenderer.invoke("startStreaming", command);
  },
  stopStreaming: () => {
    return ipcRenderer.invoke("stopStreaming");
  },
  onStreamData: (callback) => {
    ipcRenderer.on("streamData", (event, packet) => callback(packet));
  },
  offStreamData: () => {
    ipcRenderer.removeAllListeners("streamData");
  },
  getLogHistory: () => {
    return ipcRenderer.invoke("getLogHistory");
  },
  onLogData: (callback) => {
    ipcRenderer.on("logData", (event, packet) => callback(packet));
  },
  offLogData: () => {
    ipcRenderer.removeAllListeners("logData");
  },
  saveConfiguration: (configuration) => {
    return ipcRenderer.invoke("saveConfiguration", configuration);
  },
  saveLogFile: (logFile) => ipcRenderer.invoke("save-log-file", logFile),
  dumpFlightLogs: (command) => ipcRenderer.invoke("dumpFlightLogs", command),
  onFlightLogPacket: (callback) => {
    ipcRenderer.removeAllListeners("flightLogPacket");
    ipcRenderer.on("flightLogPacket", (event, packet) => callback(packet));
  },
  offFlightLogPacket: () => ipcRenderer.removeAllListeners("flightLogPacket"),
});
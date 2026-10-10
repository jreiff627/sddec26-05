/*
 * addonWorker.js - Persistent Native Addon Worker Thread
 *
 * This file runs in a dedicated Worker Thread spawned by main.js.
 * It is kept alive for the entire session rather than being created
 * and destroyed per request. This is important because:
 *
 * 1. The C addon (serial_addon.node) maintains static state between calls,
 *    specifically the verified COM port (verified_port) and whether it has
 *    been verified (port_verified). If the worker were recreated each time,
 *    these values would reset and the port handshake would run on every request.
 *
 * 2. The C serial calls are blocking/synchronous. Running them in a worker
 *    thread ensures neither the main process nor the renderer (UI) is ever
 *    blocked while waiting for a serial response.
 *
 * This worker listens for messages from main.js, each containing:
 *    - id:     A unique request ID so responses can be matched back to their caller
 *    - method: The addon function to call ("populateAll" or "updateValue")
 *    - args:   The arguments to pass to that function
 *
 * Results are posted back to main.js as { id, result } so the correct
 * Promise in main.js can be resolved.
 */
const { workerData, parentPort } = require('worker_threads');

const { addonPath } = workerData;
const addon = require(addonPath); // loaded once, stays in memory
console.log("Exported methods:", Object.keys(addon));

parentPort.on('message', ({ id, method, args }) => {
  try {
    const rawResult = addon[method](...args);
    let result;
    if (typeof rawResult === 'string') {
      result = rawResult ? JSON.parse(rawResult) : null;
    } else {
      result = rawResult;  // boolean from startStreaming/stopStreaming passes through as-is
    }
    parentPort.postMessage({ id, result });
  } catch (err) {
    console.error("Worker error:", err);
    parentPort.postMessage({ id, result: null });
  }
});
/**
 * flightLogs.js - Flight Logs card on the Error Logging page.
 *
 * Handles:
 *   - the EEPROM storage display (bytes / percentage / both)
 *   - Request Flight Logs, Save Flight Logs, and Clear Flight Logs
 *   - the clear confirmation popup
 *
 * HOOKING UP THE FIRMWARE (everything firmware-specific is in the first region):
 *   1. Add the three commands to map_command() in USBCommunication.c.
 *   2. Put the real command names in FLIGHT_LOG_CONFIG.
 *   3. Make flParseStorage() and flParseLogs() match the JSON the firmware returns.
 *   4. Set FLIGHT_LOG_CONFIG.ready = true.
 * Nothing else in this file needs to change.
 *
 * Load after log.js (createLogRow, formatLogRow, MAX_LOG_ENTRIES) and logShared.js.
 */

//#region Firmware hook-up

const FLIGHT_LOG_CONFIG = {
  ready: true,
  storageCommand: "GetFlightLogsSize",
  startCommand:   "StartFlightLogStream",
  clearCommand:   "ClearFlightLogs",
  clearPayload:   "",
};

function flParseStorage(response) {
  return {
    used:  Number(findKeyDeep(response, ["Current Usage (in bytes)"])),
    total: Number(findKeyDeep(response, ["Total (in bytes)"])),
  };
}

/* Record layout (8 bytes): [level][subsystem][event][value][timestamp u32, little-endian] */
const FL_RECORD_HEX_CHARS = 16;

/* PLACEHOLDER names: confirm against logging.h and add the rest */
const FL_LEVELS = { 0: "INFO", 1: "WARNING", 2: "ERROR" };

const FL_SUBSYSTEMS = {
  0: "ESC", 1: "DSHOT", 2: "QUATERNION", 3: "ELRS", 4: "USBC", 5: "PERIPHERAL",
};

const FL_EVENTS = {
  0: { 0: "Motor eRPM", 1: "Warning cell voltage", 2: "Minimum cell voltage",
       3: "Bad CRC", 4: "Bad packet" },
  1: { 0: "Arm", 1: "Enable telemetry", 2: "Switch motor direction",
       3: "Motor idle", 4: "Motor stop", 5: "Controller", 6: "App" },
  2: { 0: "Quaternion stream" },
  3: { 0: "ELRS stream", 1: "ELRS link" },
  4: { 0: "Connection", 1: "Invalid CRC (COM1)", 2: "Invalid CRC (COM2)",
       3: "Invalid packet (COM1)", 4: "Invalid packet (COM2)" },
  5: { 0: "IMU connection", 1: "MAG connection", 2: "BAR connection" },
};

function flDecodeRecords(hex) {
  const entries = [];
  for (let i = 0; i + FL_RECORD_HEX_CHARS <= hex.length; i += FL_RECORD_HEX_CHARS) {
    const b = [];
    for (let j = 0; j < 8; j++) b.push(parseInt(hex.substr(i + j * 2, 2), 16));
    const [level, subsystem, event, value] = b;
    const ms = (b[4] | (b[5] << 8) | (b[6] << 16) | (b[7] << 24)) >>> 0;

    const subsystemName = FL_SUBSYSTEMS[subsystem] ?? `SUBSYS ${subsystem}`;
    const eventName     = FL_EVENTS[subsystem]?.[event] ?? `event ${event}`;

    entries.push({
      source: "FW",
      level: FL_LEVELS[level] ?? "INFO",
      timestamp: `${(ms / 1000).toFixed(3)}s`,
      message: `${subsystemName}: ${eventName} (value ${value})`,
      subsystem: subsystemName,
      event: eventName,
      ms,
    });
  }
  return entries;
}

// function flParseLogs(packets) {
//   return packets
//     .filter((p) => p?.log?.data)
//     .sort((a, b) => a.log.packet - b.log.packet)
//     .flatMap((p) => flDecodeRecords(p.log.data));
// }

function flEnsureReady() {
  if (!FLIGHT_LOG_CONFIG.ready) {
    throw new Error(
      "Flight log commands are not hooked up yet. They will work once the firmware commands " +
      "are added (see FLIGHT_LOG_CONFIG in flightLogs.js).");
  }
}

//#endregion


//#region State + storage display

const flState = { used: null, total: null, busy: false, clearing: false };

const FL_EMPTY_USAGE     = 48;     // FLIGHT_LOG_START_ADDR: what an empty log area reports
const FL_CLEAR_POLL_MS   = 2000;
const FL_CLEAR_MAX_POLLS = 60;     // 60 x 2 s = 2 minutes
const flDeps = { sleep: (ms) => new Promise((resolve) => setTimeout(resolve, ms)) };

const flFormatBytes = (n) => Number(n).toLocaleString("en-US");

/* Draws the storage readouts. The view dropdown only sets data-view on the
 * panel; the CSS decides which readout(s) to show. */
function flRenderStorage() {
  const bytesEl   = document.getElementById("flightLogStorageBytes");
  const percentEl = document.getElementById("flightLogStoragePercent");
  const barEl     = document.getElementById("flightLogStorageBar");

  if (flState.clearing) {
    if (bytesEl)   bytesEl.textContent   = "Clearing…";
    if (percentEl) percentEl.textContent = "Clearing…";
    if (barEl)     barEl.value           = 0;
    return;
  }

  const known = Number.isFinite(flState.used) && Number.isFinite(flState.total) && flState.total > 0;
  const percent = known ? Math.min(100, (flState.used / flState.total) * 100) : null;

  if (bytesEl)   bytesEl.textContent   = known ? `${flFormatBytes(flState.used)} / ${flFormatBytes(flState.total)} bytes` : "-- / -- bytes";
  if (percentEl) percentEl.textContent = known ? `${percent.toFixed(1)}%` : "--%";
  if (barEl)     barEl.value           = known ? percent : 0;
}

async function flRefreshStorage() {
  if (!FLIGHT_LOG_CONFIG.storageCommand) return;   /* not implemented in firmware yet */
  flEnsureReady();
  const response = await callFirmware("populateAll", FLIGHT_LOG_CONFIG.storageCommand);
  const { used, total } = flParseStorage(response);

  if (!Number.isFinite(used) || !Number.isFinite(total)) {
    throw new Error("The storage response did not include valid used and total values.");
  }
  flState.used = used;
  flState.total = total;
  flRenderStorage();
}

//#endregion


//#region Buttons

const FL_BUTTON_IDS = ["requestFlightLogs", "saveFlightLogs", "clearFlightLogs"];

function flSetBusy(busy) {
  flState.busy = busy;
  FL_BUTTON_IDS.forEach((id) => {
    const button = document.getElementById(id);
    if (button) button.disabled = busy;
  });
}

/* Runs one action with the buttons locked and any error shown in the error modal */
async function flRun(task) {
  if (flState.busy) return;
  flSetBusy(true);
  try {
    await task();
  } catch (error) {
    reportLogError(error.message);
  } finally {
    flSetBusy(false);
  }
}

/* Replaces the list contents. An empty array shows the "no logs" message. */
function flRenderLogs(entries) {
  const list = document.getElementById("flightLogList");
  if (!list) return;
  list.replaceChildren();

  if (!entries.length) {
    const empty = document.createElement("p");
    empty.className = "log-empty";
    empty.textContent = "The drone has no stored flight logs.";
    list.appendChild(empty);
    return;
  }

  const fragment = document.createDocumentFragment();
  entries.slice(-MAX_LOG_ENTRIES).forEach((entry) => {
    const row = createLogRow(entry);
    /* createLogRow applies the Debug Log filter; flight logs are not filtered by it */
    row.classList.remove("log-filtered-out");
    fragment.appendChild(row);
  });
  list.appendChild(fragment);
  list.scrollTop = list.scrollHeight;
}

/* Adds rows to the end of the list without clearing it */
function flAppendEntries(entries) {
  const list = document.getElementById("flightLogList");
  if (!list || !entries.length) return;

  list.querySelector(".log-empty")?.remove();

  const wasAtBottom =
    list.scrollHeight - list.scrollTop - list.clientHeight <= AUTOSCROLL_THRESHOLD_PX;

  const fragment = document.createDocumentFragment();
  entries.forEach((entry) => {
    const row = createLogRow(entry);
    row.classList.remove("log-filtered-out");
    fragment.appendChild(row);
  });
  list.appendChild(fragment);
  trimLogList(list);

  if (wasAtBottom) list.scrollTop = list.scrollHeight;
}

/* Subsystems left out of the statistics (the periodic peripheral checks) */
const FL_STATS_EXCLUDE = new Set(["PERIPHERAL"]);

function flBuildSummary(entries, packets, elapsedMs) {
  const counted = entries.filter((e) => !FL_STATS_EXCLUDE.has(e.subsystem));
  const ignored = entries.length - counted.length;
  const ofLevel = (level) => counted.filter((e) => e.level === level);
  const errors = ofLevel("ERROR");
  const warnings = ofLevel("WARNING");

  const lines = [];
  const add = (level, tag, text) => lines.push({ level, tag, text });
  const tally = (list) => {
    const map = new Map();
    list.forEach((e) => {
      const key = `${e.subsystem}: ${e.event}`;
      map.set(key, (map.get(key) || 0) + 1);
    });
    return [...map.entries()];
  };

  add(errors.length ? "error" : "info", "SUMMARY",
    `Total ${counted.length} | Info ${ofLevel("INFO").length} | Warnings ${warnings.length} | Errors ${errors.length} | Packets ${packets} | Retrieval time ${(elapsedMs / 1000).toFixed(1)} s`);
  if (ignored) add("info", "SUMMARY", `Peripheral entries (not counted above): ${ignored}`);

  if (counted.length) {
    const times = counted.map((e) => e.ms);
    add("info", "SUMMARY",
      `Time span: ${(Math.min(...times) / 1000).toFixed(3)}s to ${(Math.max(...times) / 1000).toFixed(3)}s since the drone powered on`);

    const subsystems = [...new Set(counted.map((e) => e.subsystem))];
    subsystems.forEach((s) => {
      const mine = counted.filter((e) => e.subsystem === s);
      const w = mine.filter((e) => e.level === "WARNING").length;
      const x = mine.filter((e) => e.level === "ERROR").length;
      add(x ? "error" : "info", "SUMMARY", `${s}: ${mine.length} entries | ${w} warnings | ${x} errors`);
    });

    const top = tally(counted).sort((a, b) => b[1] - a[1]).slice(0, 3);
    add("info", "SUMMARY", `Most frequent: ${top.map(([k, n]) => `${k} x${n}`).join(" ; ")}`);
  }

  tally(errors).forEach(([k, n]) => add("error", "ERRORS", `${k} x${n}`));
  tally(warnings).forEach(([k, n]) => add("warning", "WARNINGS", `${k} x${n}`));
  if (!errors.length && counted.length) add("info", "SUMMARY", "No errors recorded.");

  return lines;
}

/* Stat rows look like log rows but carry fl-stat so Save Flight Logs skips them */
function flAppendStats(lines) {
  const list = document.getElementById("flightLogList");
  if (!list) return;

  const stamp = new Date().toTimeString().slice(0, 8);
  const addRow = (level, tag, text) => {
    const row = document.createElement("div");
    row.className = `log-entry fl-stat log-${level} src-fw`;
    [["log-time", stamp], ["log-source", "FW"], ["log-level", tag], ["log-message", text]]
      .forEach(([cls, value]) => {
        const span = document.createElement("span");
        span.className = cls;
        span.textContent = value;
        row.appendChild(span);
      });
    list.appendChild(row);
  };

  addRow("info", "SUMMARY", "----- Statistics -----");
  lines.forEach((l) => addRow(l.level, l.tag, l.text));
  list.scrollTop = list.scrollHeight;
}

async function flRequestLogs() {
  flEnsureReady();
  if (!window.backendAPI?.dumpFlightLogs || !window.backendAPI?.onFlightLogPacket) {
    throw new Error("Backend API not available.");
  }

  const list = document.getElementById("flightLogList");
  list?.replaceChildren();
  

  window.backendAPI.onFlightLogPacket((packet) => {
    const data = packet?.log?.data;
    if (!data) return;
    const entries = flDecodeRecords(data);
    shown += entries.length;
    flAppendEntries(entries);
  });

  let shown = 0;
  let packets = 0;
  const received = [];
  const startedAt = performance.now();

  window.backendAPI.onFlightLogPacket((packet) => {
    const data = packet?.log?.data;
    if (!data) return;
    const entries = flDecodeRecords(data);
    packets++;
    shown += entries.length;
    received.push(...entries);
    flAppendEntries(entries);
  });

  let result;
  try {
    result = await window.backendAPI.dumpFlightLogs(FLIGHT_LOG_CONFIG.startCommand);
  } finally {
    window.backendAPI.offFlightLogPacket();
  }

  if (shown === 0) flRenderLogs([]);   // shows "The drone has no stored flight logs."
  else flAppendStats(flBuildSummary(received, packets, performance.now() - startedAt));

  if (result?.error) {
    throw new Error(shown ? `${result.error} Showing the ${shown} entries received so far.` : result.error);
  }
  if (result.status < 0) {
    throw new Error(`The drone reported an error while reading flight logs (status ${result.status}). The list may be incomplete.`);
  }
  await flRefreshStorage();
}

/* Collects the rows on screen as text (same line format as the Debug Log file) */
function flCollectLogFile() {
  const rows = document.querySelectorAll("#flightLogList .log-entry:not(.fl-stat)");
  if (rows.length === 0) {
    throw new Error("There are no flight logs to save. Request them from the drone first.");
  }

  const stamp = new Date().toISOString().replace(/[:.]/g, "-");
  return {
    defaultFileName: `oscar-flight-log-${stamp}.txt`,
    content: Array.from(rows, formatLogRow).join("\n") + "\n",
  };
}

async function flSaveLogs() {
  try {
    const result = await window.backendAPI.saveLogFile(flCollectLogFile());
    if (result?.canceled) return;
  } catch (error) {
    reportLogError(error.message);
  }
}

async function flClearLogs() {
  if (flState.busy) return;

  try {
    /* Check first so the popup is not shown for something that cannot run yet */
    flEnsureReady();

    const known = Number.isFinite(flState.used);
    const summary = document.getElementById("clearFlightLogsSummary");
    if (summary) {
      summary.textContent = known
        ? `About ${flFormatBytes(flState.used)} bytes of stored log data will be erased from the drone's EEPROM. Save the logs to a file first if you want to keep them.`
        : "All log data stored on the drone's EEPROM will be erased. Save the logs to a file first if you want to keep them.";
    }

    const accepted = await openLogDialog(document.getElementById("clearFlightLogsDialog"));
    if (!accepted) return;
  } catch (error) {
    reportLogError(error.message);
    return;
  }

  await flRun(async () => {
    const before = flState.used;   // usage before the clear

    await callFirmware("updateValue", FLIGHT_LOG_CONFIG.clearCommand, FLIGHT_LOG_CONFIG.clearPayload);
    flRenderLogs([]);

    /* Nothing to wait for if usage was unknown or already at the empty baseline */
    if (!Number.isFinite(before) || before <= FL_EMPTY_USAGE) {
      await flRefreshStorage().catch(() => {});
      return;
    }

    flState.clearing = true;
    flRenderStorage();   // shows "Clearing…"
    try {
      for (let i = 0; i < FL_CLEAR_MAX_POLLS; i++) {
        await flDeps.sleep(FL_CLEAR_POLL_MS);
        try { await flRefreshStorage(); } catch { /* drone may be busy erasing; try again */ }
        if (flState.used < before) break;   // usage dropped, erase is done
      }
    } finally {
      flState.clearing = false;
      flRenderStorage();
    }
  });
}

//#endregion


//#region Init

document.addEventListener("DOMContentLoaded", () => {
  const panel = document.getElementById("flightLogStorage");
  const view  = document.getElementById("flightLogStorageView");
  if (panel && view) {
    panel.dataset.view = view.value;
    view.addEventListener("change", () => { panel.dataset.view = view.value; });
  }
  flRenderStorage();

  document.getElementById("requestFlightLogs")?.addEventListener("click", () => flRun(flRequestLogs));
  document.getElementById("saveFlightLogs")?.addEventListener("click", flSaveLogs);
  document.getElementById("clearFlightLogs")?.addEventListener("click", flClearLogs);

  /* Fill the storage display when the page opens. Quiet on failure (no drone
   * connected just leaves the dashes); the buttons report real errors. */
  if (FLIGHT_LOG_CONFIG.ready) flRefreshStorage().catch(() => {});
});

//#endregion
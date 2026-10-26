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
  /* Flip to true once the firmware commands exist. While false, the buttons show
   * a "not hooked up yet" message instead of sending an unknown command. */
  ready: false,

  /* PLACEHOLDER command names. Replace with the real ones from map_command(). */
  storageCommand: "GetLogStorageInfo",   /* populateAll: how much EEPROM log storage is used / total */
  logsCommand:    "GetFlightLogs",       /* populateAll: the stored log entries */
  clearCommand:   "ClearFlightLogs",     /* updateValue: erase the stored logs */
  clearPayload:   "",                    /* value sent with the clear command, if the firmware wants one */
};

/**
 * Turns the storage response into { used, total } in BYTES.
 * PLACEHOLDER key names: change them to what the firmware sends.
 */
function flParseStorage(response) {
  return {
    used:  Number(findKeyDeep(response, ["LogStorageUsed"])),
    total: Number(findKeyDeep(response, ["LogStorageTotal"])),
  };
}

/**
 * Turns the logs response into an array of entries.
 * Each entry can be an object { source, level, timestamp, message } or a JSON
 * string of one. The source defaults to FW if the firmware does not send one.
 * PLACEHOLDER key names: change them to what the firmware sends.
 */
function flParseLogs(response) {
  const list = Array.isArray(response) ? response : findKeyDeep(response, ["FlightLogs", "Logs"]);
  if (!Array.isArray(list)) {
    throw new Error("The flight log response did not contain a list of log entries.");
  }

  return list.map((item) => {
    let entry = item;
    if (typeof entry === "string") {
      try { entry = JSON.parse(entry); } catch { entry = { message: item }; }
    }
    if (!entry || typeof entry !== "object") entry = { message: String(item) };
    return { source: "FW", ...entry };
  });
}

function flEnsureReady() {
  if (!FLIGHT_LOG_CONFIG.ready) {
    throw new Error(
      "Flight log commands are not hooked up yet. They will work once the firmware commands " +
      "are added (see FLIGHT_LOG_CONFIG in flightLogs.js).");
  }
}

//#endregion


//#region State + storage display

const flState = { used: null, total: null, busy: false };

const flFormatBytes = (n) => Number(n).toLocaleString("en-US");

/* Draws the storage readouts. The view dropdown only sets data-view on the
 * panel; the CSS decides which readout(s) to show. */
function flRenderStorage() {
  const bytesEl   = document.getElementById("flightLogStorageBytes");
  const percentEl = document.getElementById("flightLogStoragePercent");
  const barEl     = document.getElementById("flightLogStorageBar");

  const known = Number.isFinite(flState.used) && Number.isFinite(flState.total) && flState.total > 0;
  const percent = known ? Math.min(100, (flState.used / flState.total) * 100) : null;

  if (bytesEl)   bytesEl.textContent   = known ? `${flFormatBytes(flState.used)} / ${flFormatBytes(flState.total)} bytes` : "-- / -- bytes";
  if (percentEl) percentEl.textContent = known ? `${percent.toFixed(1)}%` : "--%";
  if (barEl)     barEl.value           = known ? percent : 0;
}

async function flRefreshStorage() {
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

async function flRequestLogs() {
  flEnsureReady();
  const response = await callFirmware("populateAll", FLIGHT_LOG_CONFIG.logsCommand);
  flRenderLogs(flParseLogs(response));
  await flRefreshStorage();
}

/* Collects the rows on screen as text (same line format as the Debug Log file) */
function flCollectLogFile() {
  const rows = document.querySelectorAll("#flightLogList .log-entry");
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
    await callFirmware("updateValue", FLIGHT_LOG_CONFIG.clearCommand, FLIGHT_LOG_CONFIG.clearPayload);
    flRenderLogs([]);
    await flRefreshStorage();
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
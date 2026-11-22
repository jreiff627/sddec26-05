/**
 * rpmDisplay.js - Live Motor RPM card on the Motors page.
 *
 * Handles:
 *   - Start / Stop of the RPM data stream
 *   - the four live readouts and the scrolling list of readings
 *   - Save RPM Log and Clear List
 *
 * HOOKING UP THE FIRMWARE (everything firmware-specific is in the first region):
 *   1. Add the stream start command to map_command() / the streaming code in the C backend.
 *   2. Put the real command name in RPM_CONFIG.startCommand.
 *   3. Make rpmParsePacket() turn one stream packet into { rpm: [m1, m2, m3, m4] }.
 *   4. Set RPM_CONFIG.ready = true.
 * Nothing else in this file needs to change.
 *
 * Uses the same preload streaming API as the Setup and Receiver pages:
 * startStreaming / stopStreaming / onStreamData / offStreamData.
 * Only one data stream can run at a time, so starting this stops nothing else for you.
 *
 * Load after motors.js and errorHandler.js (showError).
 */

//#region Firmware hook-up

const RPM_CONFIG = {
  ready: true,
  startCommand: "StartERPMStream",
  motorCount: 4,
  maxRows: 500,                          /* oldest rows are dropped past this */
};

/**
 * Turns one stream packet into a reading, or null to ignore the packet.
 * Expected firmware JSON:
 *   { "name": "ERPM Data",
 *     "ERPM": { "Motor 1": { "erpm": 0 }, ..., "Motor 4": { "erpm": 0 } } }
 */
function rpmParsePacket(packet) {
  let data = packet;
  if (typeof data === "string") {
    try { data = JSON.parse(data); } catch { return null; }
  }
  if (!data || typeof data !== "object") return null;

  /* The stream also delivers the start ack and other packets; ignore anything that isn't ERPM data */
  const erpm = data.ERPM;
  if (!erpm || typeof erpm !== "object") return null;

  const rpm = [];
  for (let i = 1; i <= RPM_CONFIG.motorCount; i++) {
    rpm.push(Number(erpm[`Motor ${i}`]?.erpm));   /* NaN shows as "--" in the readout */
  }
  return { rpm };
}

function rpmEnsureReady() {
  if (!RPM_CONFIG.ready) {
    throw new Error(
      "Live RPM is not hooked up yet. It will work once the firmware stream is added " +
      "(see RPM_CONFIG in rpmDisplay.js).");
  }
}

//#endregion


//#region State + display

const rpmState = { streaming: false, busy: false, report: [] };

function rpmReportError(message) {
  if (typeof showError === "function") showError(message);
  else console.error(message);
}

function rpmTimestamp() {
  const d = new Date();
  const p = (n, w = 2) => String(n).padStart(w, "0");
  return `${p(d.getHours())}:${p(d.getMinutes())}:${p(d.getSeconds())}.${p(d.getMilliseconds(), 3)}`;
}

function rpmSetStatus(text) {
  const el = document.getElementById("rpmStatus");
  if (el) el.textContent = text;
}

function rpmSetStreamingUI(streaming) {
  const button = document.getElementById("startRpmStream");
  if (button) button.textContent = streaming ? "Stop RPM Stream" : "Start RPM Stream";
}

function rpmSetReadouts(values) {
  for (let i = 1; i <= RPM_CONFIG.motorCount; i++) {
    const el = document.getElementById(`rpmMotor${i}`);
    if (!el) continue;
    const value = values?.[i - 1];
    el.textContent = Number.isFinite(value) ? Math.round(value).toLocaleString("en-US") : "--";
  }
}

/* Same row layout as the other log lists: time | source | level | message */
function rpmAddRow(level, tag, text) {
  const list = document.getElementById("rpmList");
  if (!list) return;

  list.querySelector(".log-empty")?.remove();
  const wasAtBottom = list.scrollHeight - list.scrollTop - list.clientHeight <= 40;

  const time = rpmTimestamp();
  const row = document.createElement("div");
  row.className = `log-entry log-${level} src-fw`;
  [["log-time", time], ["log-source", "FW"], ["log-level", tag], ["log-message", text]]
    .forEach(([cls, value]) => {
      const span = document.createElement("span");
      span.className = cls;
      span.textContent = value;
      row.appendChild(span);
    });
  list.appendChild(row);

  while (list.children.length > RPM_CONFIG.maxRows) list.firstElementChild.remove();
  if (wasAtBottom) list.scrollTop = list.scrollHeight;

  rpmState.report.push(`[${time}] [FW] [${tag}] ${text}`);
  if (rpmState.report.length > RPM_CONFIG.maxRows) rpmState.report.shift();
}

function rpmClearList() {
  const list = document.getElementById("rpmList");
  if (list) {
    list.replaceChildren();
    const empty = document.createElement("p");
    empty.className = "log-empty";
    empty.textContent = "No RPM data yet. Press Start RPM Stream.";
    list.appendChild(empty);
  }
  rpmState.report = [];
  rpmSetReadouts(null);
}

/* Called for every packet the stream delivers */
function rpmHandlePacket(packet) {
  const sample = rpmParsePacket(packet);
  if (!sample || !Array.isArray(sample.rpm)) return;

  rpmSetReadouts(sample.rpm);
  rpmAddRow("info", "RPM", sample.rpm.map((v, i) => `M${i + 1} ${v}`).join(" | "));
}

//#endregion


//#region Start / stop

async function rpmStart() {
  rpmEnsureReady();
  const api = window.backendAPI;
  if (!api?.startStreaming || !api?.stopStreaming || !api?.onStreamData) {
    throw new Error("Backend API not available.");
  }

  api.offStreamData?.();
  api.onStreamData(rpmHandlePacket);

  const started = await api.startStreaming(RPM_CONFIG.startCommand);
  if (!started || started.ERROR) {
    api.offStreamData?.();
    throw new Error("Could not start the RPM stream. Check that the drone is connected and no other stream is running.");
  }
  rpmState.streaming = true;
  rpmSetStreamingUI(true);
  rpmSetStatus("Streaming");
}

async function rpmStop() {
  const api = window.backendAPI;
  try {
    await api?.stopStreaming?.();
  } finally {
    api?.offStreamData?.();
    rpmState.streaming = false;
    rpmSetStreamingUI(false);
    rpmSetStatus("Stopped");
  }
}

async function rpmToggle() {
  if (rpmState.busy) return;
  rpmState.busy = true;
  try {
    if (rpmState.streaming) await rpmStop();
    else await rpmStart();
  } catch (error) {
    rpmReportError(error.message);
  } finally {
    rpmState.busy = false;
  }
}

//#endregion


//#region Save

async function rpmSave() {
  if (!rpmState.report.length) {
    rpmReportError("There is no RPM data to save. Start the RPM stream first.");
    return;
  }
  const stamp = new Date().toISOString().replace(/[:.]/g, "-");
  try {
    await window.backendAPI.saveLogFile({
      defaultFileName: `oscar-rpm-log-${stamp}.txt`,
      content: rpmState.report.join("\n") + "\n",
    });
  } catch (error) {
    rpmReportError(error.message);
  }
}

//#endregion


//#region Init

document.addEventListener("DOMContentLoaded", () => {
  document.getElementById("startRpmStream")?.addEventListener("click", rpmToggle);
  document.getElementById("saveRpmLog")?.addEventListener("click", rpmSave);
  document.getElementById("clearRpmLog")?.addEventListener("click", rpmClearList);
});

/* Don't leave the drone streaming if the page is closed */
window.addEventListener("pagehide", () => {
  if (rpmState.streaming) {
    window.backendAPI?.stopStreaming?.();
    window.backendAPI?.offStreamData?.();
  }
});

//#endregion
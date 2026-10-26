/**
 * log.js - Renders persisted + live log entries on the Error Logging page.
 */

/* Maximum number of log rows kept on the page. Once exceeded, the oldest rows
 * are removed first. Raise this for a longer scrollback. */
const MAX_LOG_ENTRIES = 5000;

/* How close (in px) to the bottom the list must be scrolled for new entries
 * to keep auto-scrolling. Scroll up further than this and the view stays put. */
const AUTOSCROLL_THRESHOLD_PX = 40;

const KNOWN_LEVELS  = ["INFO", "WARNING", "ERROR", "TIMING"];
const KNOWN_SOURCES = ["SW", "FW"];

/* Ground Station Debug Log filter state. Everything is shown by default. */
const activeSources = new Set(KNOWN_SOURCES);
const activeLevels  = new Set(KNOWN_LEVELS);

function parseLogEntry(entry) {
  let parsed;
  try {
    parsed = typeof entry === "string" ? JSON.parse(entry) : entry;
  } catch {
    parsed = null;
  }

  if (!parsed || typeof parsed !== "object") {
    return { source: "SW", level: "INFO", timestamp: "", message: String(entry) };
  }

  return {
    source: String(parsed.source || "SW").toUpperCase(),
    level: String(parsed.level || "INFO").toUpperCase(),
    /* Older backend builds emitted this key with stray spaces (" timestamp ") */
    timestamp: parsed.timestamp ?? parsed[" timestamp "] ?? "",
    message: String(parsed.message ?? ""),
  };
}

/* True if a row with this source/level should be visible under the current
 * filter. Values outside the known lists are always shown, so odd entries
 * can't disappear. */
function passesFilter(source, level) {
  const sourceOk = !KNOWN_SOURCES.includes(source) || activeSources.has(source);
  const levelOk  = !KNOWN_LEVELS.includes(level)   || activeLevels.has(level);
  return sourceOk && levelOk;
}

/* Builds one log row. The row carries level/source classes so the CSS can
 * color the whole row (border, tint) and the individual fields. */
function createLogRow(entry) {
  const { source, level, timestamp, message } = parseLogEntry(entry);

  const levelClass  = KNOWN_LEVELS.includes(level) ? `log-${level.toLowerCase()}` : "log-info";
  const sourceClass = KNOWN_SOURCES.includes(source) ? `src-${source.toLowerCase()}` : "";

  const row = document.createElement("div");
  row.className = `log-entry ${levelClass} ${sourceClass}`.trim();

  /* Stored so the filter can re-check rows later without re-parsing */
  row.dataset.source = source;
  row.dataset.level = level;
  if (!passesFilter(source, level)) row.classList.add("log-filtered-out");

  [
    ["log-time",    timestamp],
    ["log-source",  source],
    ["log-level",   level],
    ["log-message", message],
  ].forEach(([cls, text]) => {
    const span = document.createElement("span");
    span.className = cls;
    span.textContent = text;   /* textContent (not innerHTML) so device output can't inject markup */
    row.appendChild(span);
  });

  return row;
}

function trimLogList(list) {
  while (list.childElementCount > MAX_LOG_ENTRIES) {
    list.firstElementChild.remove();
  }
}

/* Listeners that want a copy of every incoming log entry (used by integrationTests.js) */
const logTaps = new Set();

function appendLogEntry(entry) {
  const list = document.getElementById("logList");

    if (logTaps.size) {
    const parsed = parseLogEntry(entry);
    logTaps.forEach((tap) => tap(parsed));
  }
  
  if (!list) return;

  /* Measure before adding the row: only auto-scroll if the user is already at
   * the bottom, so scrolling up to read older entries isn't yanked away. */
  const wasAtBottom =
    list.scrollHeight - list.scrollTop - list.clientHeight <= AUTOSCROLL_THRESHOLD_PX;

  list.appendChild(createLogRow(entry));
  trimLogList(list);

  if (wasAtBottom) list.scrollTop = list.scrollHeight;
}

async function loadLogHistory() {
  if (!window.backendAPI?.getLogHistory) return;

  const list = document.getElementById("logList");
  if (!list) return;

  const history = await window.backendAPI.getLogHistory();
  if (!Array.isArray(history)) return;

  /* Build all rows off-DOM and insert once; much faster than appending (and
   * re-scrolling) one row at a time for thousands of entries. Prepending keeps
   * history above any live entries that arrived while it was loading. */
  const fragment = document.createDocumentFragment();
  history.slice(-MAX_LOG_ENTRIES).forEach((entry) => fragment.appendChild(createLogRow(entry)));
  list.prepend(fragment);
  trimLogList(list);

  list.scrollTop = list.scrollHeight;
}


//#region Ground Station log filter

/* Re-checks every existing row against the current filter */
function applyLogFilter() {
  const list = document.getElementById("logList");
  if (!list) return;

  list.querySelectorAll(".log-entry").forEach((row) => {
    row.classList.toggle("log-filtered-out", !passesFilter(row.dataset.source, row.dataset.level));
  });

  list.scrollTop = list.scrollHeight;
}

function initLogFilter() {
  const panel    = document.getElementById("logFilterPanel");
  const resetBtn = document.getElementById("logFilterReset");
  if (!panel) return;

  const checkboxes = panel.querySelectorAll("input[type='checkbox'][data-filter]");

  checkboxes.forEach((cb) => {
    cb.addEventListener("change", () => {
      const set = cb.dataset.filter === "source" ? activeSources : activeLevels;
      if (cb.checked) set.add(cb.value);
      else set.delete(cb.value);

      applyLogFilter();
    });
  });

  resetBtn?.addEventListener("click", () => {
    KNOWN_SOURCES.forEach((s) => activeSources.add(s));
    KNOWN_LEVELS.forEach((l) => activeLevels.add(l));
    checkboxes.forEach((cb) => { cb.checked = true; });

    applyLogFilter();
  });
}

//#endregion

//#region Ground Station log save

/* Turns one rendered row back into a single line of text, matching the
 * on-screen field order: timestamp, source, level, message. */
function formatLogRow(row) {
  const field = (cls) => row.querySelector(`.${cls}`)?.textContent ?? "";
  const time  = field("log-time");

  return [
    time ? `[${time}]` : null,
    `[${field("log-source")}]`,
    `[${field("log-level").padEnd(7)}]`,   /* pad so messages line up (longest level is WARNING) */
    field("log-message"),
  ].filter(Boolean).join(" ");
}

/* Collects the rows currently shown (respects the active filter) as plain text */
function collectGroundStationLog() {
  const list = document.getElementById("logList");
  const rows = list ? list.querySelectorAll(".log-entry:not(.log-filtered-out)") : [];

  if (rows.length === 0) {
    throw new Error("There are no log entries to save.");
  }

  const stamp = new Date().toISOString().replace(/[:.]/g, "-");

  return {
    defaultFileName: `oscar-debug-log-${stamp}.txt`,
    content: Array.from(rows, formatLogRow).join("\n") + "\n",
  };
}

function initLogSave() {
  document.getElementById("saveGroundStationLogs")?.addEventListener("click", async () => {
    try {
      const logFile = collectGroundStationLog();
      const result = await window.backendAPI.saveLogFile(logFile);
      if (result.canceled) return;
    } catch (error) {
      showError(error.message);
    }
  });
}

//#endregion


document.addEventListener("DOMContentLoaded", () => {
  initLogFilter();
  initLogSave();
  loadLogHistory();
  window.backendAPI?.onLogData?.(appendLogEntry);
});

window.addEventListener("beforeunload", () => {
  window.backendAPI?.offLogData?.();
});
/**
 * log.js - Renders persisted + live log entries on the Error Logging page.
 */

/* Maximum number of log rows kept on the page. Once exceeded, the oldest rows
 * are removed first. Raise this for a longer scrollback. */
const MAX_LOG_ENTRIES = 5000;

/* How close (in px) to the bottom the list must be scrolled for new entries
 * to keep auto-scrolling. Scroll up further than this and the view stays put. */
const AUTOSCROLL_THRESHOLD_PX = 40;

const KNOWN_LEVELS  = ["INFO", "WARNING", "ERROR"];
const KNOWN_SOURCES = ["SW", "FW"];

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

/* Builds one log row. The row carries level/source classes so the CSS can
 * color the whole row (border, tint) and the individual fields. */
function createLogRow(entry) {
  const { source, level, timestamp, message } = parseLogEntry(entry);

  const levelClass  = KNOWN_LEVELS.includes(level) ? `log-${level.toLowerCase()}` : "log-info";
  const sourceClass = KNOWN_SOURCES.includes(source) ? `src-${source.toLowerCase()}` : "";

  const row = document.createElement("div");
  row.className = `log-entry ${levelClass} ${sourceClass}`.trim();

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

function appendLogEntry(entry) {
  const list = document.getElementById("logList");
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

document.addEventListener("DOMContentLoaded", () => {
  loadLogHistory();
  window.backendAPI?.onLogData?.(appendLogEntry);
});

window.addEventListener("beforeunload", () => {
  window.backendAPI?.offLogData?.();
});
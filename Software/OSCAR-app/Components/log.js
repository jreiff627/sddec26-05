/**
 * log.js - Renders persisted + live log entries on the Error Logging page.
 */

function parseLogEntry(entry) {
  try {
    return typeof entry === "string" ? JSON.parse(entry) : entry;
  } catch {
    return { source: "SW", level: "INFO", timestamp: "", message: String(entry) };
  }
}

function appendLogEntry(entry) {
  const list = document.getElementById("logList");
  if (!list) return;

  const parsed = parseLogEntry(entry);
  const row = document.createElement("div");
  row.className = `log-entry log-${(parsed.level || "info").toLowerCase()}`;

  const fields = [parsed.timestamp, parsed.source, parsed.level, parsed.message];
  fields.forEach((text, i) => {
    const span = document.createElement("span");
    span.className = ["log-time", "log-source", "log-level", "log-message"][i];
    span.textContent = text || "";
    row.appendChild(span);
  });

  list.appendChild(row);
  list.scrollTop = list.scrollHeight;
}

async function loadLogHistory() {
  if (!window.backendAPI?.getLogHistory) return;
  const history = await window.backendAPI.getLogHistory();
  if (Array.isArray(history)) history.forEach(appendLogEntry);
}

document.addEventListener("DOMContentLoaded", () => {
  loadLogHistory();
  window.backendAPI?.onLogData?.(appendLogEntry);
});

window.addEventListener("beforeunload", () => {
  window.backendAPI?.offLogData?.();
});
/**
 * firmwareTests.js - Firmware Unit Tests card on the Error Logging page.
 *
 * The user clicks Run Firmware Tests, command 0x8700 ("RunFirmwareTests") is sent
 * to the firmware, and the per-sensor results it reports (IMU, BAR, MAG) are listed
 * here with a sensor filter and a statistics summary. This is different from
 * integrationTests.js, which tests the communication between the firmware and
 * OSCAR Ground Station.
 *
 * IMPORTANT (timeouts): the C module waits FW_TEST_TIMEOUT_MS for the reply to this
 * command and sends it only once (no retries), so the tests are never re-triggered.
 *
 * Load after logShared.js (callFirmware, findKeyDeep, reportLogError).
 */

//#region Firmware hook-up

const FW_TEST_CONFIG = {
  ready: true,

  triggerCommand: "RunFirmwareTests",   /* sent with updateValue */
  triggerPayload: "1",                  /* change to "" if 0x8700 takes no payload */

  /* One-step firmware: leave null. The reply to the trigger command already holds
   * the results. Two-step firmware: put the "get results" command name here. */
  resultsCommand: null,
  pollMs: 500,
  timeoutMs: 60000,
};

/* Sensors that get a filter checkbox. Results from any other sensor are always shown. */
const FW_SENSORS = ["IMU", "BAR", "MAG"];

/**
 * Turns the firmware reply into { done, tests }.
 *   tests - [{ sensor, name, status: "pass"|"fail"|"skip", timeMs, reason, details }]
 * Expected shape: { "Test1": { time, Sensor, Name, passed, Reason, Details: {...} }, "Test2": ... }
 */
function fwtParseResults(response) {
  let data = response;
  if (typeof data === "string") {
    try { data = JSON.parse(data); } catch { return { done: false, tests: [] }; }
  }
  if (!data || typeof data !== "object") return { done: false, tests: [] };

  const errKey = Object.keys(data).find((k) => k.trim().toUpperCase() === "ERROR");
  if (errKey) throw new Error(String(data[errKey]));

  const keys = Object.keys(data)
    .filter((k) => /^test\s*\d+$/i.test(k.trim()))
    .sort((a, b) => parseInt(a.replace(/\D/g, ""), 10) - parseInt(b.replace(/\D/g, ""), 10));
  if (!keys.length) return { done: false, tests: [] };

  const tests = keys.map((key) => {
    const item = data[key];
    if (!item || typeof item !== "object") {
      return { sensor: "?", name: key, status: "fail", timeMs: 0, reason: "unreadable test entry", details: {} };
    }
    return {
      sensor: String(item.Sensor ?? "?").trim().toUpperCase(),
      name:   String(item.Name ?? key).trim(),
      status: fwtNormalizeStatus(item.passed ?? item.Passed ?? item.Result),
      timeMs: Number(item.time) || 0,
      reason: String(item.Reason ?? "").trim(),
      details: item.Details && typeof item.Details === "object" ? item.Details : {},
    };
  });
  return { done: true, tests };
}

function fwtNormalizeStatus(value) {
  const text = String(value).trim().toLowerCase();
  if (["pass", "passed", "ok", "true", "1", "done"].includes(text)) return "pass";
  if (["skip", "skipped"].includes(text)) return "skip";
  return "fail";
}

function fwtEnsureReady() {
  if (!FW_TEST_CONFIG.ready) {
    throw new Error("The firmware unit tests are not hooked up yet (see FW_TEST_CONFIG in firmwareTests.js).");
  }
}

//#endregion


//#region State + rows

const fwtState = { running: false, report: [] };
const fwtActiveSensors = new Set(FW_SENSORS);

const fwtDelay = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

const FW_RESULTS = ["PASS", "FAIL", "SKIP"];
const fwtActiveResults = new Set(FW_RESULTS);

/* Unknown sensors/results are always shown so odd entries can't disappear */
function fwtPassesFilter(sensor, result) {
  const sensorOk = !FW_SENSORS.includes(sensor) || fwtActiveSensors.has(sensor);
  const resultOk = !FW_RESULTS.includes(result) || fwtActiveResults.has(result);
  return sensorOk && resultOk;
}

function fwtTimestamp() {
  const d = new Date();
  const p = (n, w = 2) => String(n).padStart(w, "0");
  return `${p(d.getHours())}:${p(d.getMinutes())}:${p(d.getSeconds())}.${p(d.getMilliseconds(), 3)}`;
}

function fwtSetStatus(text) {
  const el = document.getElementById("firmwareTestStatus");
  if (el) el.textContent = text;
}

function fwtSetRunning(running) {
  const runBtn  = document.getElementById("runFirmwareTests");
  const saveBtn = document.getElementById("saveFirmwareTestResults");
  if (runBtn)  { runBtn.disabled = running; runBtn.textContent = running ? "Running..." : "Run Firmware Tests"; }
  if (saveBtn) saveBtn.disabled = running;
}

/* One row in the results list. Pass meta.sensor for rows the sensor filter should
 * control; rows without it (run status, statistics) are always visible. */
function fwtCreateRow(meta = {}) {
  const list = document.getElementById("firmwareTestResults");
  list.querySelector(".log-empty")?.remove();

  const row = document.createElement("div");
  const make = (cls) => {
    const span = document.createElement("span");
    span.className = cls;
    row.appendChild(span);
    return span;
  };
  const timeEl = make("log-time");
  const srcEl  = make("log-source");
  const lvlEl  = make("log-level");
  const msgEl  = make("log-message");
  if (meta.sensor) { row.dataset.sensor = meta.sensor; row.dataset.result = meta.result ?? ""; }
  list.appendChild(row);

  const set = (level, tag, text) => {
    const hidden = meta.sensor && !fwtPassesFilter(meta.sensor, meta.result);
    row.className = `log-entry log-${level} src-fw${hidden ? " log-filtered-out" : ""}`;
    timeEl.textContent = fwtTimestamp();
    srcEl.textContent  = "FW";
    lvlEl.textContent  = tag;
    msgEl.textContent  = text;
    list.scrollTop = list.scrollHeight;
  };

  return {
    set,
    final(level, tag, text) {
      set(level, tag, text);
      fwtState.report.push(`[${timeEl.textContent}] [${tag}] ${text}`);
    },
  };
}

function fwtFormatTest(t) {
  const parts = [`${t.sensor} #${t.name}`, `fw time ${t.timeMs} ms`];
  if (t.reason) parts.push(t.reason);
  const detailText = Object.entries(t.details).map(([k, v]) => `${k}=${v}`).join(", ");
  if (detailText) parts.push(detailText);
  return parts.join(" | ");
}

//#endregion

//#region Test filter (mirrors the Ground Station Debug Log filter)

function fwtApplyFilter() {
  const list = document.getElementById("firmwareTestResults");
  if (!list) return;

  list.querySelectorAll(".log-entry[data-sensor]").forEach((row) => {
    row.classList.toggle("log-filtered-out", !fwtPassesFilter(row.dataset.sensor, row.dataset.result));
  });

  list.scrollTop = list.scrollHeight;
}

function fwtInitFilter() {
  const panel    = document.getElementById("firmwareFilterPanel");
  const resetBtn = document.getElementById("firmwareFilterReset");
  if (!panel) return;

  const checkboxes = panel.querySelectorAll("input[type='checkbox'][data-fwt-filter]");

  checkboxes.forEach((cb) => {
    cb.addEventListener("change", () => {
      const set = cb.dataset.fwtFilter === "sensor" ? fwtActiveSensors : fwtActiveResults;
      if (cb.checked) set.add(cb.value);
      else set.delete(cb.value);
      fwtApplyFilter();
    });
  });

  resetBtn?.addEventListener("click", () => {
    FW_SENSORS.forEach((s) => fwtActiveSensors.add(s));
    FW_RESULTS.forEach((r) => fwtActiveResults.add(r));
    checkboxes.forEach((cb) => { cb.checked = true; });
    fwtApplyFilter();
  });
}

//#endregion
//#region Statistics

function fwtBuildSummary(tests, totalMs, roundTripMs) {
  const passed  = tests.filter((t) => t.status === "pass");
  const failed  = tests.filter((t) => t.status === "fail");
  const skipped = tests.filter((t) => t.status === "skip");
  const executed = passed.length + failed.length;

  const lines = [];
  const add = (level, tag, text) => lines.push({ level, tag, text });
  const pct = (n, d) => (d > 0 ? `${((n / d) * 100).toFixed(1)}% (${n}/${d})` : "n/a");

  add(failed.length ? "error" : "info", "SUMMARY",
    `Total ${tests.length} | Passed ${passed.length} | Failed ${failed.length} | Skipped ${skipped.length} | Run time ${(totalMs / 1000).toFixed(1)} s`);
  add("info", "SUMMARY", `Pass rate: ${pct(passed.length, executed)} - all executed tests`);

  /* Per sensor, in first-seen order */
  const sensors = [...new Set(tests.map((t) => t.sensor))];
  sensors.forEach((s) => {
    const mine = tests.filter((t) => t.sensor === s);
    const p = mine.filter((t) => t.status === "pass").length;
    const f = mine.filter((t) => t.status === "fail").length;
    const k = mine.filter((t) => t.status === "skip").length;
    add(f ? "error" : "info", "SUMMARY", `${s}: ${p}/${mine.length - k} passed | ${f} failed | ${k} skipped`);
  });

  const fwTotal = tests.reduce((sum, t) => sum + t.timeMs, 0);
  add("info", "SUMMARY",
    `Firmware test time: total ${fwTotal} ms | ${tests.map((t) => `${t.sensor} #${t.name} ${t.timeMs} ms`).join(" ; ")}`);
  add("info", "SUMMARY", `Command round trip (trigger -> results received): ${(roundTripMs / 1000).toFixed(2)} s`);

  failed.forEach((t) => add("error", "FAILED", `${t.sensor} #${t.name} - ${t.reason || "failed"}`));
  skipped.forEach((t) => add("warning", "SKIPPED", `${t.sensor} #${t.name} - ${t.reason || "skipped"}`));
  if (!failed.length && executed) add("info", "SUMMARY", "No failed tests.");

  return { lines, passed: passed.length, failed: failed.length, skipped: skipped.length };
}

//#endregion


//#region Run + save

async function fwtRun() {
  if (fwtState.running) return;

  try {
    fwtEnsureReady();
  } catch (error) {
    reportLogError(error.message);
    return;
  }

  fwtState.running = true;
  fwtState.report = [`OSCAR Firmware Unit Test Report - ${new Date().toLocaleString()}`, ""];
  fwtSetRunning(true);
  fwtSetStatus("Running...");
  document.getElementById("firmwareTestResults").innerHTML = "";

  const startedAt = performance.now();
  let roundTripMs = 0;
  const startRow = fwtCreateRow();
  startRow.set("info", "RUN", "Sending the start command to the firmware (this can take a few seconds)...");

  let tests = [];
  let failure = null;

  try {
    let parsed = fwtParseResults(
      await callFirmware("updateValue", FW_TEST_CONFIG.triggerCommand, FW_TEST_CONFIG.triggerPayload));

    /* Two-step firmware: poll the results command until the firmware says it is done */
    if (FW_TEST_CONFIG.resultsCommand) {
      startRow.set("info", "RUN", "Tests started. Waiting for the firmware to finish...");
      const deadline = performance.now() + FW_TEST_CONFIG.timeoutMs;
      while (!parsed.done) {
        if (performance.now() > deadline) {
          throw new Error(`Timed out after ${FW_TEST_CONFIG.timeoutMs / 1000} s waiting for the firmware test results.`);
        }
        await fwtDelay(FW_TEST_CONFIG.pollMs);
        parsed = fwtParseResults(await callFirmware("populateAll", FW_TEST_CONFIG.resultsCommand));
      }
    }

    if (!parsed.done) throw new Error("The firmware did not return any test results.");
    tests = parsed.tests;
  } catch (error) {
    failure = error.message;
  }
  roundTripMs = performance.now() - startedAt;

  if (failure) {
    startRow.final("error", "FAIL", failure);
  } else {
    startRow.final("info", "DONE", `Firmware reported ${tests.length} test result(s).`);
    tests.forEach((t) => {
      const level = t.status === "fail" ? "error" : t.status === "skip" ? "warning" : "info";
      fwtCreateRow({ sensor: t.sensor, result: t.status.toUpperCase() }).final(level, t.status.toUpperCase(), fwtFormatTest(t));
    });

    fwtCreateRow().final("info", "SUMMARY", "----- Statistics -----");
    const summary = fwtBuildSummary(tests, performance.now() - startedAt, roundTripMs);
    summary.lines.forEach((l) => fwtCreateRow().final(l.level, l.tag, l.text));

    fwtSetStatus(`Complete - ${summary.passed} passed, ${summary.failed} failed, ${summary.skipped} skipped`);
  }

  if (failure) fwtSetStatus("Failed - see the results list");

  fwtState.running = false;
  fwtSetRunning(false);
}

function fwtSave() {
  if (!fwtState.report.length) {
    reportLogError("Run the firmware tests first - there are no results to save.");
    return;
  }

  const d = new Date();
  const p = (n) => String(n).padStart(2, "0");
  const stamp = `${d.getFullYear()}${p(d.getMonth() + 1)}${p(d.getDate())}-${p(d.getHours())}${p(d.getMinutes())}${p(d.getSeconds())}`;

  const blob = new Blob([fwtState.report.join("\n")], { type: "text/plain" });
  const url = URL.createObjectURL(blob);
  const a = document.createElement("a");
  a.href = url;
  a.download = `oscar-firmware-tests-${stamp}.txt`;
  document.body.appendChild(a);
  a.click();
  a.remove();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}

//#endregion


//#region Init

document.addEventListener("DOMContentLoaded", () => {
  fwtInitFilter();
  document.getElementById("runFirmwareTests")?.addEventListener("click", fwtRun);
  document.getElementById("saveFirmwareTestResults")?.addEventListener("click", fwtSave);
});

//#endregion
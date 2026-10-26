/**
 * firmwareTests.js - Firmware Unit Tests card on the Error Logging page.
 *
 * The user clicks Run Firmware Tests, a value is sent to the firmware to trigger
 * its built-in unit tests, and the results the firmware reports are listed here.
 * This is different from integrationTests.js, which tests the communication
 * between the firmware and OSCAR Ground Station.
 *
 * HOOKING UP THE FIRMWARE (everything firmware-specific is in the first region):
 *   1. Add the command(s) to map_command() in USBCommunication.c.
 *   2. Put the real command name and trigger value in FW_TEST_CONFIG.
 *   3. Make fwtParseResults() match the JSON the firmware returns.
 *   4. Set FW_TEST_CONFIG.ready = true.
 *
 * IMPORTANT (timeouts): the C module waits about 1 second for a reply and retries
 * up to 3 times, RESENDING the command each time. If the firmware needs longer than
 * that to run its tests before replying, the command would be sent again and the
 * tests triggered again. Either have the firmware acknowledge right away and report
 * later (set resultsCommand below), or give this command a longer timeout in the C
 * module.
 *
 * Load after logShared.js (callFirmware, findKeyDeep, reportLogError).
 */

//#region Firmware hook-up

const FW_TEST_CONFIG = {
  /* Flip to true once the firmware command exists. While false, the Run button
   * shows a "not hooked up yet" message instead of sending an unknown command. */
  ready: false,

  /* PLACEHOLDERS. Replace with the real command name and trigger value. */
  triggerCommand: "RunFirmwareTests",   /* sent with updateValue */
  triggerPayload: "1",                  /* the value that tells the firmware to start */

  /* One-step firmware: leave null. The reply to the trigger command already holds
   * the results. Two-step firmware: put the "get results" command name here. After the
   * trigger, it is polled with populateAll until fwtParseResults() reports done. */
  resultsCommand: null,
  pollMs: 500,
  timeoutMs: 60000,
};

/**
 * Turns a firmware response into { done, tests }.
 *   done  - true once the firmware has finished and the list is complete
 *   tests - [{ name, status: "pass" | "fail" | "skip", detail }]
 * PLACEHOLDER key names: change them to what the firmware sends.
 */
function fwtParseResults(response) {
  const list = Array.isArray(response) ? response : findKeyDeep(response, ["TestResults", "Results"]);
  if (!Array.isArray(list)) return { done: false, tests: [] };

  const tests = list.map((item, i) => {
    if (!item || typeof item !== "object") {
      return { name: String(item), status: "fail", detail: "unreadable test entry" };
    }
    const pick = (keys, fallback = "") => {
      const found = findKeyDeep(item, keys);
      return found === undefined ? fallback : found;
    };
    return {
      name:   String(pick(["Name", "Test"], `Test ${i + 1}`)),
      status: fwtNormalizeStatus(pick(["Result", "Status", "Passed"])),
      detail: String(pick(["Detail", "Message", "Info"])),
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
    throw new Error(
      "The firmware unit tests are not hooked up yet. They will work once the firmware command " +
      "is added (see FW_TEST_CONFIG in firmwareTests.js).");
  }
}

//#endregion


//#region State + rows

const fwtState = { running: false, report: [] };

const fwtDelay = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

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

/* One row in the results list, using the same row classes as the other logs.
 * set() redraws it in place; final() also records it for the saved report. */
function fwtCreateRow() {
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
  list.appendChild(row);

  const set = (level, tag, text) => {
    row.className = `log-entry log-${level} src-fw`;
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
  const startRow = fwtCreateRow();
  startRow.set("info", "RUN", "Sending the start command to the firmware...");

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

  if (failure) {
    startRow.final("error", "FAIL", failure);
  } else {
    startRow.final("info", "DONE", `Firmware reported ${tests.length} test result(s).`);
  }

  const counts = { pass: 0, fail: 0, skip: 0 };
  tests.forEach((test) => {
    counts[test.status]++;
    const level = test.status === "fail" ? "error" : test.status === "skip" ? "warning" : "info";
    fwtCreateRow().final(level, test.status.toUpperCase(),
      test.detail ? `${test.name} | ${test.detail}` : test.name);
  });

  if (!failure) {
    const seconds = ((performance.now() - startedAt) / 1000).toFixed(1);
    fwtCreateRow().final(counts.fail ? "error" : "info", "SUMMARY",
      `Total ${tests.length} | Passed ${counts.pass} | Failed ${counts.fail} | Skipped ${counts.skip} | Run time ${seconds} s`);
  }

  fwtSetStatus(failure
    ? "Failed - see the results list"
    : `Complete - ${counts.pass} passed, ${counts.fail} failed, ${counts.skip} skipped`);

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
  document.getElementById("runFirmwareTests")?.addEventListener("click", fwtRun);
  document.getElementById("saveFirmwareTestResults")?.addEventListener("click", fwtSave);
});

//#endregion
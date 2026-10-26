/**
 * integrationTests.js - Integration Tests section of the Error Logging page.
 *
 * Calls every command exposed by USBCommunication.c through window.backendAPI,
 * checks that a usable response came back, and reports per call:
 *   - pass / fail / skip
 *   - round-trip time (frontend call -> response received)
 *   - attempts / retries used inside write_to_port()
 * followed by aggregate statistics (pass rate, packet-level accuracy,
 * latency percentiles, retries, list of failures).
 *
 * Retries are not returned by the C addon, so they are inferred from the
 * "Attempt N..." log lines write_to_port() emits. This relies on log.js
 * forwarding every incoming log entry to `logTaps` (see the small edit in
 * appendLogEntry). Load this file AFTER log.js.
 */

//#region Configuration

/** Log lines reach the page over IPC some time after a call returns. Instead of
 * a fixed delay, each call waits until its final backend log line (see the
 * _TERMINALS lists) has arrived, so attempts are never mixed between calls.
 * If that line never shows up within IT_LOG_TIMEOUT_MS, attempts are reported
 * as "n/a" and the call is counted as a single attempt in the statistics. */
const IT_LOG_TIMEOUT_MS = 3000;
const IT_LOG_POLL_MS    = 25;
const IT_LOG_GRACE_MS   = 30;

/** write_to_port() logs a "Timing:" line AFTER "Valid response received". If the backend
 * emits it, wait up to this long for it so it can be shown on the result row. */
const IT_TIMING_WAIT_MS = 1500;

/* Last log line write_to_port()/populateAll()/updateValue() emit for a call */
const IT_DEFAULT_TERMINALS = [
  /^Valid response received/,
  /^All retries failed/,
  /^Invalid header/,
  /^Port verification failed/,
  /^Failed to (open|find to) COM port/,
  /^Reconnection to port failed/,
];
const IT_STREAM_START_TERMINALS = [
  /^Streaming started/,
  /^Stream already running/,
  /^Invalid header in startStreaming/,
  /^Command port verification failed/,
  /^Stream port verification failed/,
  /^Failed to (send start-streaming|create)/,
];
const IT_STREAM_STOP_TERMINALS = [/^Streaming stopped/, /^Stream is not running/];

/* Dropdown display text (what the device reports) -> option value (what the page sends) */
const IT_METER_SOURCE_MAP = {
  "Onboard ADC":     "adc",
  "ESC Telemetry":   "esc",
  "External Sensor": "external",
};

/* How long each stream is sampled, and how many packets count as "receiving". */
const IT_STREAM_SAMPLE_MS   = 2000;
const IT_STREAM_MIN_PACKETS = 1;

/* Max characters of a response shown in a result row */
const IT_PREVIEW_CHARS = 140;

/**
 * Test plan, run in order. Groups:
 *   read        - getters only (always runs)
 *   settings    - writes back the value the device just reported (no net change)
 *   streaming   - start / sample / stop each data stream
 *   calibration - calibration + reset commands (may overwrite stored data)
 *   motors      - motor commands (REMOVE PROPS; may change motor config)
 *
 * kind "populate"  -> backendAPI.populateAll(command)
 * kind "update"    -> backendAPI.updateValue(command, payload)
 * kind "roundtrip" -> read a value from source.command's response, write it back
 * kind "stream"    -> start / count packets / stop
 *
 * expect (optional) - checks run on the parsed response; any miss FAILS the test
 *   ("unexpected response"). "Key" = key must exist anywhere in the response.
 *   "Key=Value" = key must exist and equal Value (case-insensitive).
 * quirk (optional) - a response that passes today but looks wrong. It is flagged
 *   as a warning on the row and in the summary so it isn't forgotten. When the
 *   firmware is fixed the expect check will fail - update expect and drop quirk.
 */
const INTEGRATION_TESTS = [
  /* ---------- read ---------- */
  { group: "read", kind: "populate", command: "GetConnection", preflight: true,
    expect: ["Connected"] },
  { group: "read", kind: "populate", command: "GetHomePageData",
    expect: ["HomePageValues", "FirmwareVersion", "PilotName", "DroneName"] },
  { group: "read", kind: "populate", command: "GetFrimwareVersion", /* spelling matches map_command() */
    expect: ["VersionNumber"] },
  { group: "read", kind: "populate", command: "GetInitialValuesVolt",
    expect: ["VoltagePageValues", "VoltMeterSource", "CurrentMeterSource", "MinCellVoltage", "WarningCellVoltage"] },
  { group: "read", kind: "populate", command: "GetPowerStateConnection",
    expect: ["Connected"] },
  { group: "read", kind: "populate", command: "GetPowerStateBatVolt",
    expect: ["Battery Voltage"] },
  { group: "read", kind: "populate", command: "GetPowerStatemAhUsed",
    expect: ["mAh Used"] },
  { group: "read", kind: "populate", command: "GetPowerStateCurrentDraw",
    expect: ["Current Draw"] },
  { group: "read", kind: "populate", command: "GetSetupPortPageData",
    expect: ["SetupPortPageValues", "I2CPorts", "SPIPorts", "UARTPorts"] },
  { group: "read", kind: "populate", command: "GetMotorPage",
    expect: ["Motor Direction", "ESC / Motor Features"] },
  { group: "read", kind: "populate", command: "GetDShotSpeed",
    expect: ["SetDShotSpeed=Done"] },
  { group: "read", kind: "populate", command: "GetReceiverPage",
    expect: ["ReceiverPageValues", "ReceiverValues"] },
  /* Negative test: an unmapped command must come back as an error */
  { group: "read", kind: "update", command: "NotARealCommand", payload: "", expectError: true },

  /** ---------- settings (write back current value) ----------
   * `keys` are the response keys searched (case-insensitive, any nesting depth).
   * Adjust them to match your firmware JSON. If no key is found, or a dropdown
   * reports display text instead of the raw value, the test is SKIPPED instead
   * of writing a guess to the drone. Add `payload: "..."` to force a value. */
  { group: "settings", kind: "roundtrip", command: "VoltMeterSource",     valueMap: IT_METER_SOURCE_MAP,
    source: { command: "GetInitialValuesVolt", keys: ["VoltMeterSource"] },
    expect: ["SetVoltMeterSource=Done"] },
  { group: "settings", kind: "roundtrip", command: "CurrentMeterSource",  valueMap: IT_METER_SOURCE_MAP,
    source: { command: "GetInitialValuesVolt", keys: ["CurrentMeterSource"] },
    expect: ["SetCurrentMeterSource=Done"] },
  { group: "settings", kind: "roundtrip", command: "MinCellVoltage",      numericOnly: true,
    source: { command: "GetInitialValuesVolt", keys: ["MinCellVoltage"] },
    expect: ["SetMinCellVoltage=Done"] },
  { group: "settings", kind: "roundtrip", command: "WarningCellVoltage",  numericOnly: true,
    source: { command: "GetInitialValuesVolt", keys: ["WarningCellVoltage"] },
    expect: ["SetWarningCellVoltage=Done"] },
  { group: "settings", kind: "roundtrip", command: "SetPilotName",
    source: { command: "GetHomePageData", keys: ["PilotName"] },
    expect: ["PilotName=Done"] },
  { group: "settings", kind: "roundtrip", command: "SetDroneName",
    source: { command: "GetHomePageData", keys: ["DroneName"] },
    expect: ["DroneName=Done"] },

  /* ---------- streaming ---------- */
  /* StopStreamingQuaternionData (0x8501) is sent internally by stopStreaming() */
  { group: "streaming", kind: "stream", command: "StartStreamingQuaternionData" },
  /* stopStreaming() always sends 0x8501, so 0x8503 is exercised explicitly afterwards */
  { group: "streaming", kind: "stream", command: "StartReceiverStreamData",
    extraStop: "StopReceiverStreamData", extraExpect: ["Stopped=True"] },

  /* ---------- calibration (off by default) ---------- */
  { group: "calibration", kind: "update", command: "GetAccelCal", payload: "",
    expect: ["ResetCalToDefault=Done"] },
  { group: "calibration", kind: "update", command: "GetGyroCal", payload: "",
    expect: ["ResetCalToDefault=Done"] },
  { group: "calibration", kind: "update", command: "GetMagCal", payload: "",
    expect: ["ResetCalToDefault=Done"] },
  { group: "calibration", kind: "update", command: "GetSetAngleMode",      payload: "", expect: ["SetAngleMode=Done"] },
  { group: "calibration", kind: "update", command: "SetStickMin",          payload: "", expect: ["SetStickMin=Done"] },
  { group: "calibration", kind: "update", command: "SetStickCenter",       payload: "", expect: ["SetStickCenter=Done"] },
  { group: "calibration", kind: "update", command: "SetStickMax",          payload: "", expect: ["SetStickMax=Done"] },
  { group: "calibration", kind: "update", command: "GetResetCalToDefault", payload: "", expect: ["ResetCalToDefault=Done"] }, /* destructive, runs last */

  /* ---------- motors (off by default; ends in a stopped state) ---------- */
  { group: "motors", kind: "update", command: "SetMotorStop",                  payload: "",  expect: ["SetMotorStop=Done"] },
  { group: "motors", kind: "update", command: "ReleaseMotorStop",              payload: "",  expect: ["ReleaseMotorStop=Done"] },
  { group: "motors", kind: "update", command: "SetMotorControlEnable",         payload: "",  expect: ["SetMotorControlEnable=Done"] },
  { group: "motors", kind: "update", command: "SetMotorOneThrottle",           payload: "0", expect: ["SetMotorOneThrottle=Done"] },
  { group: "motors", kind: "update", command: "SetMotorTwoThrottle",           payload: "0", expect: ["SetMotorTwoThrottle=Done"] },
  { group: "motors", kind: "update", command: "SetMotorThreeThrottle",         payload: "0", expect: ["SetMotorThreeThrottle=Done"] },
  { group: "motors", kind: "update", command: "SetMotorFourThrottle",          payload: "0", expect: ["SetMotorFourThrottle=Done"] },
  { group: "motors", kind: "update", command: "SetMotorThrottleMaster",        payload: "0", expect: ["SetMasterThrottle=Done"] },
  { group: "motors", kind: "update", command: "SetUARTTelemetryLineEnabled",   payload: "",  expect: ["SetUARTTelemetryLineEnabled=Done"] },
  { group: "motors", kind: "update", command: "SetUARTTelemetryLineDisabled",  payload: "",  expect: ["SetUARTTelemetryLineDisabled=Done"] },
  { group: "motors", kind: "update", command: "SetMotorsRevered",              payload: "",  expect: ["SetMotorsReversed=Done"] },
  { group: "motors", kind: "update", command: "SetMotorsDefault",              payload: "",  expect: ["SetMotorsDefault=Done"] },
  { group: "motors", kind: "update", command: "SetMotorIdle",                  payload: "",  expect: ["SetMotorIdleValue=Done"] },
  { group: "motors", kind: "update", command: "SetMotorStop",                  payload: "",  expect: ["SetMotorStop=Done"] },
  { group: "motors", kind: "update", command: "SetMotorControlDisable",        payload: "",  expect: ["SetMotorControlDisable=Done"] },
];

//#endregion


//#region State + small helpers

const itState = {
  running: false,
  abort: false,
  streamActive: false,
  expectTiming: undefined, /* set to false once a call shows the backend emits no "Timing:" line */
  report: [],       /* plain-text lines for Save Test Results */
};

const itDelay = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

function itTimestamp() {
  const d = new Date();
  const p = (n, w = 2) => String(n).padStart(w, "0");
  return `${p(d.getHours())}:${p(d.getMinutes())}:${p(d.getSeconds())}.${p(d.getMilliseconds(), 3)}`;
}

function itSetStatus(text) {
  const el = document.getElementById("integrationTestStatus");
  if (el) el.textContent = text;
}

function itReportError(message) {
  if (typeof showError === "function") showError(message);
  else console.error(message);
}

function itTruncate(text, max) {
  return text.length > max ? text.slice(0, max) + "…" : text;
}

const itFmtMs  = (ms) => `${ms.toFixed(1)} ms`;
const itFmtPct = (num, den) => (den > 0 ? `${((num / den) * 100).toFixed(1)}% (${num}/${den})` : "n/a");

function itPercentile(sorted, p) {
  if (!sorted.length) return null;
  const idx = Math.min(sorted.length - 1, Math.max(0, Math.ceil((p / 100) * sorted.length) - 1));
  return sorted[idx];
}

/* Depth-limited, case-insensitive search for a primitive value under any of `keys` */
function itDeepFind(obj, keys, depth = 0) {
  if (!obj || typeof obj !== "object" || depth > 4) return undefined;
  const wanted = keys.map((k) => k.toLowerCase());

  for (const [k, v] of Object.entries(obj)) {
    if (wanted.includes(k.trim().toLowerCase()) && v !== null && typeof v !== "object") return v;
  }
  for (const v of Object.values(obj)) {
    const found = itDeepFind(v, keys, depth + 1);
    if (found !== undefined) return found;
  }
  return undefined;
}

//#endregion


//#region Result rows

/** Creates one row in the results list. set() redraws it in place, so a row can
 * show "RUN" while the call is in flight and the final verdict afterwards.
 * Uses the same log-entry / log-info|warning|error classes as the other logs. */
function itCreateRow() {
  const list = document.getElementById("integrationTestResults");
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
    row.className = `log-entry log-${level}`;
    timeEl.textContent = itTimestamp();
    srcEl.textContent  = "TEST";
    lvlEl.textContent  = tag;
    msgEl.textContent  = text;
    list.scrollTop = list.scrollHeight;
  };

  return {
    set,
    final(level, tag, text) {
      set(level, tag, text);
      itState.report.push(`[${timeEl.textContent}] [${tag}] ${text}`);
    },
  };
}

function itFormatResult(r) {
  if (r.status === "skip") return `${r.name} | skipped: ${r.reason}`;

  const parts = [r.name, itFmtMs(r.durationMs)];
  if (r.attempts !== undefined) {
    parts.push(`attempts ${r.attempts ?? "n/a"}`, `retries ${r.retries ?? "n/a"}`);
  }
  if (r.rescanned) parts.push("port re-scan");
  if (r.timing) parts.push(r.timing);
  if (r.reason) parts.push(r.reason);
  if (r.preview) parts.push(`response: ${r.preview}`);
  if (r.status === "fail" && r.logIssues?.length) {
    parts.push(`log: ${r.logIssues.slice(-2).join(" / ")}`);
  }
  return parts.join(" | ");
}

function itSkip(name, reason, group) {
  const result = { name, group, status: "skip", reason };
  itCreateRow().final("warning", "SKIP", itFormatResult(result));
  return result;
}

//#endregion


//#region Timing + retry capture

/* Collects log entries (via log.js's logTaps) while a call is in flight */
function itBeginLogCapture() {
  const available = typeof logTaps !== "undefined" && !!window.backendAPI?.onLogData;
  const entries = [];
  const tap = (entry) => entries.push(entry);
  if (available) logTaps.add(tap);

  return {
    available,
    end() {
      if (available) logTaps.delete(tap);
      return entries;
    },
  };
}

/* Resolves true once a log line matching any terminal pattern has arrived */
async function itWaitForTerminal(logs, terminals, timeoutMs) {
  const deadline = performance.now() + timeoutMs;
  while (performance.now() < deadline) {
    if (logs.some((l) => terminals.some((re) => re.test(l.message.trim())))) {
      await itDelay(IT_LOG_GRACE_MS);
      return true;
    }
    await itDelay(IT_LOG_POLL_MS);
  }
  return false;
}

/** Runs fn(), timing it from call to resolved promise, then waits for the
 * call's final log line so its attempt count is complete. */
async function itTimedCall(fn, terminals = IT_DEFAULT_TERMINALS) {
  const capture = itBeginLogCapture();
  const logs = [];
  const t0 = performance.now();
  let value;
  let thrown = null;

  /* Collect continuously so nothing is missed while we wait */
  const tap = (entry) => logs.push(entry);
  if (capture.available) logTaps.add(tap);

  try {
    value = await fn();
  } catch (err) {
    thrown = err;
  }

  const durationMs = performance.now() - t0;
  const logsComplete = capture.available
    ? await itWaitForTerminal(logs, terminals, IT_LOG_TIMEOUT_MS)
    : false;

  /* Pick up the backend's phase-timing line if this build emits one */
  if (logsComplete && itState.expectTiming !== false &&
      logs.some((l) => /^Valid response received/.test(l.message.trim())) &&
      !logs.some((l) => /^Timing:/.test(l.message.trim()))) {
    const gotTiming = await itWaitForTerminal(logs, [/^Timing:/], IT_TIMING_WAIT_MS);
    if (!gotTiming) itState.expectTiming = false;
  }

  if (capture.available) logTaps.delete(tap);
  capture.end();

  return { value, thrown, durationMs, logs, logsAvailable: capture.available, logsComplete };
}

function itSummarizeLogs(logs) {
  return {
    /* write_to_port() logs "Attempt N..." once per attempt */
    attempts: logs.filter((l) => l.source === "SW" && /^Attempt \d+/.test(l.message)).length,
    /* find_com_port() logs "Testing COMx..." when the port had to be re-discovered */
    timing: ((logs.find((l) => /^Timing:/.test(l.message.trim())) || {}).message || "").trim(),
    rescanned: logs.some((l) => /^Testing /.test(l.message)),
    issues: logs
      .filter((l) => l.level === "WARNING" || l.level === "ERROR")
      .map((l) => l.message.trim()),
  };
}

//#endregion


//#region Running a single call

/* Finds `key` at any depth (case-insensitive). Returns { found, value }. */
function itFindKey(obj, key, depth = 0) {
  if (!obj || typeof obj !== "object" || depth > 5) return { found: false };
  const want = key.trim().toLowerCase();

  for (const [k, v] of Object.entries(obj)) {
    if (k.trim().toLowerCase() === want) return { found: true, value: v };
  }
  for (const v of Object.values(obj)) {
    const hit = itFindKey(v, key, depth + 1);
    if (hit.found) return hit;
  }
  return { found: false };
}

/* Runs "Key" / "Key=Value" checks against a parsed response; returns problems */
function itCheckExpected(parsed, expect) {
  const problems = [];
  for (const spec of expect) {
    const eq   = spec.indexOf("=");
    const key  = eq === -1 ? spec : spec.slice(0, eq);
    const want = eq === -1 ? null : spec.slice(eq + 1);

    const hit = itFindKey(parsed, key);
    if (!hit.found) {
      problems.push(`missing key "${key}"`);
    } else if (want !== null &&
               String(hit.value).trim().toLowerCase() !== want.trim().toLowerCase()) {
      problems.push(`"${key}" is ${JSON.stringify(hit.value)}, expected "${want}"`);
    }
  }
  return problems;
}

/** Decides whether a populateAll/updateValue response counts as "received".
 * Handles both parsed objects and raw JSON strings. */
function itEvaluateResponse(raw) {
  if (raw === null || raw === undefined) {
    return { received: false, ok: false, reason: "No response (null)", parsed: null };
  }

  let parsed = raw;
  if (typeof raw === "string") {
    if (!raw.trim()) return { received: false, ok: false, reason: "Empty response", parsed: null };
    try {
      parsed = JSON.parse(raw);
    } catch {
      return { received: true, ok: true, parsed: raw, note: "non-JSON response" };
    }
  }

  if (parsed && typeof parsed === "object") {
    const errKey = Object.keys(parsed).find((k) => k.trim().toUpperCase() === "ERROR");
    if (errKey) {
      return { received: true, ok: false, reason: `ERROR: ${parsed[errKey]}`, parsed };
    }
  }
  return { received: true, ok: true, parsed };
}

/**
 * Generic "make one call, time it, judge it, show it" step.
 * spec: { name, group, fn, evaluate(value) -> {status, reason?, preview?},
 *         countLatency? }
 */
async function itRunCall(spec) {
  const row = itCreateRow();
  row.set("info", "RUN", `${spec.name} …`);

  const call = await itTimedCall(spec.fn, spec.terminals || IT_DEFAULT_TERMINALS);
  const verdict = call.thrown
    ? { status: "fail", reason: `Exception: ${call.thrown?.message || call.thrown}` }
    : spec.evaluate(call.value);

  const info = itSummarizeLogs(call.logs);
  /* null = unknown (no log forwarding, or the call's final log line never arrived) */
  const attempts = call.logsAvailable && call.logsComplete ? info.attempts : null;
  const retries  = attempts === null ? null : Math.max(0, attempts - 1);

  const result = {
    name: spec.name,
    group: spec.group,
    status: verdict.status,
    reason: verdict.reason || "",
    preview: verdict.preview || "",
    quirk: verdict.quirk || "",
    durationMs: call.durationMs,
    attempts,
    retries,
    rescanned: info.rescanned,
    timing: info.timing,
    logIssues: info.issues,
    countLatency: spec.countLatency !== false,
    negative: !!spec.negative, /* expected-error test: excluded from all statistics */
  };

  const level = result.status === "fail" ? "error"
              : (retries > 0 || result.rescanned || result.quirk) ? "warning"
              : "info";
  row.final(level, result.status === "pass" ? "PASS" : "FAIL", itFormatResult(result));
  return result;
}

/* populateAll / updateValue wrapper */
async function itRunCommand({ api, command, payload = "", expectError = false, expect = [], quirk = "", group, ctx }) {
  const name = api === "populateAll"
    ? `populateAll("${command}")`
    : `updateValue("${command}", ${JSON.stringify(payload)})`;

  const fn = () => (api === "populateAll"
    ? window.backendAPI.populateAll(command)
    : window.backendAPI.updateValue(command, payload));

  const evaluate = (raw) => {
    const ev = itEvaluateResponse(raw);

    if (expectError) {
      return ev.received && !ev.ok
        ? { status: "pass", reason: "error returned as expected", preview: itTruncate(ev.reason, IT_PREVIEW_CHARS) }
        : { status: "fail", reason: "expected an error response but the call succeeded" };
    }

    if (!ev.ok) return { status: "fail", reason: ev.reason };

    if (api === "populateAll" && ev.parsed && typeof ev.parsed === "object") {
      ctx.responses[command] = ev.parsed; /* reused by the round-trip tests */
    }
    const text = typeof ev.parsed === "string" ? ev.parsed : JSON.stringify(ev.parsed);
    const preview = itTruncate(text ?? "", IT_PREVIEW_CHARS);

    const problems = itCheckExpected(ev.parsed, expect);
    if (problems.length) {
      return { status: "fail", reason: `unexpected response: ${problems.join("; ")}`, preview };
    }

    return {
      status: "pass",
      reason: quirk ? `known quirk: ${quirk}` : (ev.note || ""),
      preview,
      quirk,
    };
  };

  return itRunCall({ name, group, fn, evaluate, negative: expectError });
}

//#endregion


//#region Test kinds

async function itRunRoundTrip(test, ctx) {
  const label = `updateValue("${test.command}", …)`;
  let payload = test.payload;

  if (payload === undefined) {
    const page = ctx.responses[test.source.command];
    if (!page) {
      return [itSkip(label, `${test.source.command} was not read successfully`, test.group)];
    }

    const current = itDeepFind(page, test.source.keys);
    if (current === undefined) {
      return [itSkip(label, `no "${test.source.keys.join('" / "')}" value found in ${test.source.command} response`, test.group)];
    }

    payload = String(current);

    if (test.valueMap) {
      const hit = Object.entries(test.valueMap)
        .find(([text]) => text.toLowerCase() === payload.trim().toLowerCase());
      if (!hit) {
        return [itSkip(label, `no option mapping for reported value "${payload}"`, test.group)];
      }
      payload = hit[1];
    }

    if (test.numericOnly && !/^-?\d+(\.\d+)?$/.test(payload.trim())) {
      return [itSkip(label,
        `current value "${payload}" is display text, not the raw value the page sends (set an explicit payload)`,
        test.group)];
    }
  }

  return [await itRunCommand({
    api: "updateValue", command: test.command, payload,
    expect: test.expect, group: test.group, ctx,
  })];
}

async function itRunStream(test, ctx) {
  const api = window.backendAPI;
  const results = [];

  if (!api.startStreaming || !api.stopStreaming || !api.onStreamData) {
    return [itSkip(test.command, "streaming API not exposed by preload", test.group)];
  }

  let packets = 0;
  let packetsAtReady = 0;
  let firstPacketMs = null;
  let tReady = null; /* set the moment startStreaming() returns */

  api.offStreamData?.();
  api.onStreamData(() => {
    packets++;
    /* 0 = data was already flowing when start returned */
    if (firstPacketMs === null) firstPacketMs = tReady === null ? 0 : performance.now() - tReady;
  });

  try {
    /* 1. start */
    const start = await itRunCall({
      name: `startStreaming("${test.command}")`,
      group: test.group,
      fn: async () => {
        itState.streamActive = true;
        const started = await api.startStreaming(test.command);
        tReady = performance.now();
        packetsAtReady = packets;
        return started;
      },
      terminals: IT_STREAM_START_TERMINALS,
      countLatency: false, /* includes stream-port discovery; not comparable to a command round trip */
      evaluate: (v) => (v === true
        ? { status: "pass" }
        : { status: "fail", reason: `returned ${JSON.stringify(v)}` }),
    });
    results.push(start);

    /* 2. packets actually arriving */
    if (start.status === "pass") await itDelay(IT_STREAM_SAMPLE_MS);

    const ok = packets >= IT_STREAM_MIN_PACKETS;
    const packetResult = {
      name: `stream data (${test.command})`,
      group: test.group,
      status: ok ? "pass" : "fail",
      durationMs: firstPacketMs ?? 0,
      countLatency: false,
      reason: ok
        ? `${packets} packets total, ${packets - packetsAtReady} in the ${IT_STREAM_SAMPLE_MS} ms window (~${((packets - packetsAtReady) / (IT_STREAM_SAMPLE_MS / 1000)).toFixed(1)}/s), first packet ${firstPacketMs < 1 ? "already flowing when start returned" : itFmtMs(firstPacketMs) + " after start returned"}`
        : "no stream packets received",
    };
    itCreateRow().final(ok ? "info" : "error", ok ? "PASS" : "FAIL", itFormatResult(packetResult));
    results.push(packetResult);

    /* 3. stop */
    if (start.status === "pass") {
      results.push(await itRunCall({
        name: "stopStreaming()",
        group: test.group,
        fn: () => api.stopStreaming(),
        terminals: IT_STREAM_STOP_TERMINALS,
        countLatency: false, /* includes joining the stream thread */
        evaluate: (v) => (v === true
          ? { status: "pass" }
          : { status: "fail", reason: `returned ${JSON.stringify(v)}` }),
      }));
      itState.streamActive = false;
    } else {
      results.push(itSkip("stopStreaming()", "stream never started", test.group));
    }
  } finally {
    api.offStreamData?.();
    if (itState.streamActive) {
      try { await api.stopStreaming(); } catch { /* best effort */ }
      itState.streamActive = false;
    }
  }

  if (test.extraStop) {
    results.push(await itRunCommand({
      api: "updateValue", command: test.extraStop, payload: "",
      expect: test.extraExpect, group: test.group, ctx,
    }));
  }
  return results;
}

async function itExecuteTest(test, ctx) {
  switch (test.kind) {
    case "populate":
      return [await itRunCommand({
        api: "populateAll", command: test.command,
        expect: test.expect, quirk: test.quirk, group: test.group, ctx,
      })];
    case "update":
      return [await itRunCommand({
        api: "updateValue", command: test.command, payload: test.payload ?? "",
        expectError: !!test.expectError, expect: test.expect, quirk: test.quirk,
        group: test.group, ctx,
      })];
    case "roundtrip":
      return itRunRoundTrip(test, ctx);
    case "stream":
      return itRunStream(test, ctx);
    default:
      return [itSkip(test.command, `unknown test kind "${test.kind}"`, test.group)];
  }
}

//#endregion


//#region Summary

function itBuildSummary(results, totalMs, abortNote) {
  /* The deliberate-failure test is reported separately and excluded from every percentage */
  const negatives = results.filter((r) => r.negative);
  const counted   = results.filter((r) => !r.negative);

  const executed = counted.filter((r) => r.status !== "skip");
  const passed   = executed.filter((r) => r.status === "pass");
  const failed   = executed.filter((r) => r.status === "fail");
  const skipped  = counted.filter((r) => r.status === "skip");

  /** Every real device call counts (rows from itRunCall carry an `attempts` field).
   * A call with no observed attempt data is treated as one attempt, so nothing
   * is dropped from the denominators. */
  const comms         = executed.filter((r) => r.attempts !== undefined);
  const attemptsOf    = (r) => Math.max(1, r.attempts ?? 1);
  const retriesOf     = (r) => attemptsOf(r) - 1;
  const totalAttempts = comms.reduce((s, r) => s + attemptsOf(r), 0);
  const totalRetries  = comms.reduce((s, r) => s + retriesOf(r), 0);
  const successes     = comms.filter((r) => r.status === "pass").length;
  const firstTry      = comms.filter((r) => r.status === "pass" && retriesOf(r) === 0).length;
  const unknown       = comms.filter((r) => r.attempts === null).length;
  const maxRetry      = comms.reduce((best, r) => (retriesOf(r) > (best ? retriesOf(best) : -1) ? r : best), null);

  const timed   = passed.filter((r) => r.countLatency);
  const sorted  = timed.map((r) => r.durationMs).sort((a, b) => a - b);
  const avgMs   = sorted.length ? sorted.reduce((s, v) => s + v, 0) / sorted.length : null;
  const slowest = executed.filter((r) => r.countLatency)
    .sort((a, b) => b.durationMs - a.durationMs).slice(0, 3);

  const lines = [];
  const add = (level, tag, text) => lines.push({ level, tag, text });

  if (abortNote) add("warning", "SUMMARY", abortNote);

  add("info", "SUMMARY",
    `Total ${counted.length} | Passed ${passed.length} | Failed ${failed.length} | Skipped ${skipped.length} | Run time ${(totalMs / 1000).toFixed(1)} s`);
  add("info", "SUMMARY", `Pass rate: ${itFmtPct(passed.length, executed.length)} - all executed tests`);
  add("info", "SUMMARY",
    `USB communication accuracy (packet level): ${itFmtPct(successes, totalAttempts)} - successful exchanges / total attempts across ${comms.length} device calls`);
  add("info", "SUMMARY",
    `First-try success: ${itFmtPct(firstTry, comms.length)} - device calls that needed no retry`);
  add("info", "SUMMARY",
    comms.length
      ? `Retries: total ${totalRetries} | average ${(totalRetries / comms.length).toFixed(2)} per call | max ${retriesOf(maxRetry)} (${maxRetry.name})`
      : "Retries: no device calls recorded");
  if (unknown) {
    add("warning", "SUMMARY",
      `Attempt data unavailable for ${unknown} call(s) (final log line not received within ${IT_LOG_TIMEOUT_MS} ms) - counted as 1 attempt`);
  }
  add("info", "SUMMARY",
    avgMs === null
      ? "Latency: no successful calls"
      : `Latency (passed calls, streaming start/stop excluded): avg ${itFmtMs(avgMs)} | median ${itFmtMs(itPercentile(sorted, 50))} | p95 ${itFmtMs(itPercentile(sorted, 95))} | min ${itFmtMs(sorted[0])} | max ${itFmtMs(sorted[sorted.length - 1])}`);
  if (slowest.length) {
    add("info", "SUMMARY", `Slowest: ${slowest.map((r) => `${r.name} ${itFmtMs(r.durationMs)}`).join(" ; ")}`);
  }

  const streamCalls = executed.filter((r) => r.attempts !== undefined && !r.countLatency);
  if (streamCalls.length) {
    add("info", "SUMMARY",
      `Streaming start/stop excluded from latency stats (start includes stream-port discovery, stop waits for the stream thread): ${streamCalls.map((r) => `${r.name} ${itFmtMs(r.durationMs)}`).join(" ; ")}`);
  }

  passed.filter((r) => r.quirk).forEach((r) =>
    add("warning", "NOTE", `${r.name} - known quirk: ${r.quirk}`));

  negatives.forEach((r) =>
    add(r.status === "pass" ? "info" : "error", "SUMMARY",
      `Expected-error test (not counted above): ${r.name} - ${r.status.toUpperCase()}`));

  if (failed.length) {
    failed.forEach((r) => add("error", "FAILED", `${r.name} - ${r.reason || "failed"}`));
  } else if (executed.length) {
    add("info", "SUMMARY", "No failed calls.");
  }
  skipped.forEach((r) => add("warning", "SKIPPED", `${r.name} - ${r.reason}`));

  return { lines, passed: passed.length, failed: failed.length, skipped: skipped.length };
}

//#endregion


//#region Orchestration

/* Same popup style as the Load & Save warnings */
async function itConfirmRiskyGroups(groups) {
  const summary = document.getElementById("integrationConfirmSummary");
  if (summary) {
    const names = [];
    if (groups.has("calibration")) names.push("Calibration & reset");
    if (groups.has("motors")) names.push("Motors");
    summary.textContent = `Enabled groups that can change the drone: ${names.join(" and ")}.`;
  }
  return openLogDialog(document.getElementById("integrationConfirmDialog"));
}

function itGetEnabledGroups() {
  const groups = new Set(["read"]);
  document.querySelectorAll("#integrationOptions input[data-test-group]").forEach((cb) => {
    if (cb.checked) groups.add(cb.dataset.testGroup);
  });
  return groups;
}

function itSetRunningUI(running) {
  const runBtn  = document.getElementById("runIntegrationTests");
  const saveBtn = document.getElementById("saveIntegrationResults");
  if (runBtn)  runBtn.textContent = running ? "Stop Tests" : "Run Integration Tests";
  if (saveBtn) saveBtn.disabled = running;
  document.querySelectorAll("#integrationOptions input").forEach((cb) => { cb.disabled = running; });
}

async function runIntegrationTests() {
  /* Second click while running = stop after the current call */
  if (itState.running) {
    itState.abort = true;
    itSetStatus("Stopping after current call…");
    return;
  }

  const api = window.backendAPI;
  if (!api?.populateAll || !api?.updateValue) {
    itReportError("Backend API not available - cannot run integration tests.");
    return;
  }

  const groups = itGetEnabledGroups();
  if ((groups.has("motors") || groups.has("calibration")) && !(await itConfirmRiskyGroups(groups))) {
    return;
  }

  itState.running = true;
  itState.abort = false;
  itState.report = [];
  itSetRunningUI(true);
  document.getElementById("integrationTestResults").innerHTML = "";

  const plan = INTEGRATION_TESTS.filter((t) => groups.has(t.group));
  const ctx = { responses: {} };
  const results = [];
  const startedAt = performance.now();
  let abortNote = null;

  itState.report.push(`OSCAR Integration Test Report - ${new Date().toLocaleString()}`);
  itState.report.push(`Groups: ${[...groups].join(", ")}`);
  itState.report.push("");

  try {
    for (let i = 0; i < plan.length; i++) {
      if (itState.abort) {
        abortNote = `Stopped by user after ${i} of ${plan.length} tests.`;
        break;
      }

      itSetStatus(`Running ${i + 1}/${plan.length}: ${plan[i].command}`);
      const out = await itExecuteTest(plan[i], ctx);
      results.push(...out);

      /* No point hammering a missing device: every call would trigger a full port scan */
      if (plan[i].preflight && out.some((r) => r.status === "fail")) {
        abortNote = "Device did not respond to GetConnection - remaining tests aborted.";
        break;
      }
    }
  } catch (err) {
    abortNote = `Test runner crashed: ${err?.message || err}`;
    console.error("Integration tests failed:", err);
  } finally {
    if (itState.streamActive) {
      try { await api.stopStreaming(); } catch { /* best effort */ }
      itState.streamActive = false;
    }
  }

  const summary = itBuildSummary(results, performance.now() - startedAt, abortNote);

  itCreateRow().final("info", "SUMMARY", "----- Statistics -----\n\n");
  summary.lines.forEach((l) => itCreateRow().final(l.level, l.tag, l.text));

  itSetStatus(
    `${abortNote ? "Aborted" : "Complete"} - ${summary.passed} passed, ${summary.failed} failed, ${summary.skipped} skipped`);

  itState.running = false;
  itSetRunningUI(false);
}

//#endregion


//#region Save results

function itDownloadText(filename, text) {
  const blob = new Blob([text], { type: "text/plain" });
  const url = URL.createObjectURL(blob);
  const a = document.createElement("a");
  a.href = url;
  a.download = filename;
  document.body.appendChild(a);
  a.click();
  a.remove();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}

function saveIntegrationResults() {
  if (!itState.report.length) {
    itReportError("Run the integration tests first - there are no results to save.");
    return;
  }
  const d = new Date();
  const p = (n) => String(n).padStart(2, "0");
  const stamp = `${d.getFullYear()}${p(d.getMonth() + 1)}${p(d.getDate())}-${p(d.getHours())}${p(d.getMinutes())}${p(d.getSeconds())}`;
  itDownloadText(`oscar-integration-tests-${stamp}.txt`, itState.report.join("\n"));
}

//#endregion


//#region Init

document.addEventListener("DOMContentLoaded", () => {
  document.getElementById("runIntegrationTests")?.addEventListener("click", runIntegrationTests);
  document.getElementById("saveIntegrationResults")?.addEventListener("click", saveIntegrationResults);
});

/* Don't leave the drone streaming if the page is closed mid-test */
window.addEventListener("pagehide", () => {
  if (itState.streamActive) window.backendAPI?.stopStreaming?.();
});

//#endregion
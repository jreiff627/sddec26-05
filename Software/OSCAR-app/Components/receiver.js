/* --------------UI Functionalities -------------- */

//#region Channel Definitions

// Static config for each RC channel. min/max are the range the firmware

const CHANNELS = [
    { label: 'Roll   (AIL)', color: '#FF9F68', min: 1000, max: 2000, value: 1500 },
    { label: 'Pitch  (ELE)', color: '#3B82F6', min: 1000, max: 2000, value: 1500 },
    { label: 'Throttle',     color: '#3DDC97', min: 1000, max: 2000, value: 1000 },
    { label: 'Yaw    (RUD)', color: '#c084fc', min: 1000, max: 2000, value: 1500 },
];

// How far (in degrees) the attitude indicators rotate at full stick deflection
const MAX_INDICATOR_DEG = 45;

//#endregion


//#region Channel Bar Rendering

// Build channel bars on page load
const grid = document.getElementById('channelGrid');
CHANNELS.forEach((ch, i) => {
    grid.innerHTML += `
        <div class="channel-row">
            <div class="channel-label-row">
                <span>${ch.label}</span>
                <span id="chVal${i}">${ch.value}</span>
            </div>
            <div class="channel-track">
                <div class="channel-fill" id="chFill${i}"></div>
            </div>
        </div>`;
});

// Style via JS (inline style attributes are blocked by the CSP).
// Done after the loop because += on innerHTML recreates the elements each pass.
CHANNELS.forEach((ch, i) => {
    const fill = document.getElementById('chFill' + i);
    fill.style.width = channelPercent(i, ch.value) + '%';
    fill.style.background = ch.color;
});

/**
 * Converts a raw channel value into a 0-100 fill percentage
 * @param {number} i - Channel index
 * @param {number} val - Raw channel value
 * @returns {number}
 */
function channelPercent(i, val) {
    const { min, max } = CHANNELS[i];
    return Math.max(0, Math.min(100, ((val - min) / (max - min)) * 100));
}

/**
 * Converts a raw channel value into -1..1 (stick deflection from center)
 */
function channelNormalized(i, val) {
    const { min, max } = CHANNELS[i];
    return Math.max(-1, Math.min(1, ((val - min) / (max - min)) * 2 - 1));
}

/**
 * Updates a single channel's fill bar and numeric label
 * @param {number} i - Channel index
 * @param {number} val - New raw value
 */
function updateChannel(i, val) {
    if (typeof val !== 'number') return;
    document.getElementById('chFill' + i).style.width = channelPercent(i, val) + '%';
    document.getElementById('chVal' + i).textContent = val.toFixed(0);
}

/**
 * Rotates the roll / pitch / yaw indicators based on the channel values
 * Channel order: 0 = Roll, 1 = Pitch, 2 = Throttle, 3 = Yaw
 */
function updateAttitudeIndicators(roll, pitch, yaw) {
    const set = (lineId, labelId, chIdx, val) => {
        if (typeof val !== 'number') return;
        const deg = channelNormalized(chIdx, val) * MAX_INDICATOR_DEG;
        document.getElementById(lineId).setAttribute('transform', `rotate(${deg})`);
        document.getElementById(labelId).textContent = deg.toFixed(0) + '°';
    };
    set('rollLine',  'attRoll',  0, roll);
    set('pitchLine', 'attPitch', 1, pitch);
    set('yawArrow',  'attYaw',   3, yaw);
}

/**
 * Resets all channel bars and indicators back to default values
 * (used when streaming stops)
 */
function resetChannels() {
    CHANNELS.forEach((ch, i) => updateChannel(i, ch.value));
    ['attRoll', 'attPitch', 'attYaw'].forEach(id =>
        document.getElementById(id).textContent = '0°');
    ['rollLine', 'pitchLine', 'yawArrow'].forEach(id =>
        document.getElementById(id).setAttribute('transform', 'rotate(0)'));
}

//#endregion


/* --------------Backend Connection Functionalities--------------*/

//#region Backend Connection

/**
 * Writes telemetry values into every DOM element that declares a
 * [data-telemetry] attribute whose key matches a property in 'flat'
 * @param {Object|null} flat
 */
function updateTelemetry(flat) {
    if (!flat) return;
    document.querySelectorAll("[data-telemetry]").forEach(el => {
        const key = el.dataset.telemetry;
        if (flat[key] === undefined) return;
        if (key === 'linkConnected') return; // handled below
        el.textContent = flat[key];
    });

    // Reflect connection state on the status pill
    if (flat.linkConnected !== undefined) {
        const v = String(flat.linkConnected).toLowerCase();
        const connected = v === 'connected' || v === '1' || v === 'true';
        const el = document.getElementById('statusConnected');
        el.textContent = connected ? 'Connected' : 'Disconnected';
        el.classList.toggle('connected', connected);
    }
}

/**
 * Attaches debounced input/change listeners to all data-setting elements
 */
function attachUpdateListeners() {
    document.querySelectorAll("[data-setting]").forEach(el => {
        const eventType = (el.type === "checkbox" || el.tagName === "SELECT") ? "change" : "input";
        const debouncedSend = debounce(() => sendUpdate(el), 300);
        el.addEventListener(eventType, debouncedSend);
    });
}

/**
 * Returns a debounced version of fn that delays invocation until the
 * delay in ms has passed
 * @param {Function} fn - The function to debounce
 * @param {number} delay - The delay in ms
 * @returns {Function}
 */
function debounce(fn, delay) {
    let timer = null;
    return function (...args) {
        clearTimeout(timer);
        timer = setTimeout(() => fn.apply(this, args), delay);
    };
}

/**
 * Converts the receiver-page response object from the backend into a
 * flat key/value map that can be fed directly to populateSettings/updateTelemetry
 * @param {Object} data - Raw response from the GetReceiverPage backend call
 * @returns {Object} flat - Flattened settings/telemetry map
 */
function flattenReceiverData(data) {
    const flat = {};

    const rv = data.ReceiverValues;
    if (!rv) return flat;

    // Receiver connection status (Link Status pill)
    if (rv["Receiver Status"] !== undefined) flat.linkConnected = rv["Receiver Status"];

    // Communication protocol (Receiver Configuration box)
    if (rv["Receiver Protocol"] !== undefined) flat.communicationProtocol = rv["Receiver Protocol"];

    // Serial protocol (Receiver Configuration box). The firmware key is misspelled "Reciever"
    if (rv["Serial Reciever Protocol"] !== undefined) flat.serialProtocol = rv["Serial Reciever Protocol"];

    // Link protocol (Link Status -> Protocol row). Also misspelled "Reciever" in the firmware
    if (rv["Reciever Protocol"] !== undefined) flat.linkProtocol = rv["Reciever Protocol"];

    // Stick settings
    if (rv["Stick Min"] !== undefined)    flat.StickMin    = rv["Stick Min"];
    if (rv["Stick Center"] !== undefined) flat.StickCenter = rv["Stick Center"];
    if (rv["Stick Max"] !== undefined)    flat.StickMax    = rv["Stick Max"];

    return flat;
}

// Helper to update an element with a value, using a custom formatter
function updateElement(el, value, formatter) {
    if (!el) return;
    if (typeof value === 'number') {
        el.textContent = formatter(value);
    } else {
        el.textContent = "--";
    }
}

/**
 * Writes the live link stats from the stream into the Link Status rows
 * (same approach as updateFCInfo in setupAndPort.js)
 */
function updateLinkInfo(linkQuality, rssi, snr, txPower) {
    const lqEl    = document.querySelector("[data-telemetry='linkQuality']");
    const rssiEl  = document.querySelector("[data-telemetry='linkRSSI']");
    const snrEl   = document.querySelector("[data-telemetry='linkSNR']");
    const txPwrEl = document.querySelector("[data-telemetry='linkTXPower']");

    const intFormatter = (val) => val.toFixed(0);

    updateElement(lqEl,    linkQuality, intFormatter);
    updateElement(rssiEl,  rssi,        intFormatter);
    updateElement(snrEl,   snr,         intFormatter);
    updateElement(txPwrEl, txPower,     intFormatter);
}

/**
 * Populates every data-setting UI element with the matching value from flat.
 * Numeric inputs are clamped to their declared min/max attributes.
 * Stores each written value in data-last-value to enable change checking.
 * @param {Object|null} flat - Flattened settings map
 */
function populateSettings(flat) {
    if (!flat) return;
    console.log("populateSettings flat:", flat);
    document.querySelectorAll("[data-setting]").forEach(el => {
        const key = el.dataset.setting;
        if (flat[key] === undefined) return;
        if (el.dataset.group && (el.type === "text" || el.type === "number") &&
            !isConfigurationSettingCached(el)) return;

        const value = flat[key];

        if (el.type === "checkbox") {
            el.checked = value === 1 || value === "1" || value === true;
        } else if (el.tagName === "SELECT") {
            el.value = String(value);
        } else if (el.tagName === "SPAN") {
            el.textContent = String(value);
        } else {
            // Clamp numeric inputs to their min/max bounds
            const min = el.min != "" ? Number(el.min) : -Infinity;
            const max = el.max != "" ? Number(el.max) : Infinity;
            let safeValue = Number(value);

            if (safeValue < min) safeValue = min;
            if (safeValue > max) safeValue = max;
            el.value = String(safeValue);
        }

        // Cache the written value for sendUpdate
        el.dataset.lastValue = String(value);
    });
}

/**
 * Fetches the full receiver-page state from backend and refreshes the UI
 */
async function refreshBackendStatus() {
    if (!window.backendAPI) {
        console.error("Backend API not available!");
        return;
    }

    await restoreCachedConfiguration();
    const data = await window.backendAPI.populateAll("GetReceiverPage");
    if (!data) {
        showError();
        return;
    }

    if (data.ERROR) {
        showError(data.ERROR);
        return;
    }

    const flat = flattenReceiverData(data);
    populateSettings(flat);
    await seedUncachedSettings(flat);
    await restoreCachedConfiguration();
    updateTelemetry(flat);
}

/**
 * Sends a single setting change to the backend if the value has actually changed.
 * Uses data-cmd / data-cmd-on / data-cmd-off attributes on the element to determine
 * which backend command to invoke (falls back to the element id).
 * @param {HTMLElement} element - The data-setting element that was modified
 */
async function sendUpdate(element) {
    const settingKey = element.dataset.setting;
    let newValue = element.type === "checkbox" ? (element.checked ? "1" : "0") : element.value;

    // Skip if the value hasn't actually changed
    if (element.dataset.lastValue === newValue) return;
    element.dataset.lastValue = newValue;

    const cmdOn  = element.dataset.cmdOn;
    const cmdOff = element.dataset.cmdOff;
    const cmd    = element.dataset.cmd;

    let command;
    if (cmdOn && cmdOff) {
        command = element.checked ? cmdOn : cmdOff;
    } else if (cmd) {
        command = cmd;
    } else if (element.id) {
        command = element.id;
    } else {
        console.warn("No command mapped for setting:", settingKey);
        return;
    }

    console.log("Sending command:", command, "value:", newValue);

    const raw = await window.backendAPI.updateValue(command, newValue);
    console.log("Raw response:", raw);

    let response;
    try {
        response = raw ? (typeof raw === 'string' ? JSON.parse(raw) : raw) : null;
    } catch (e) {
        console.error("Failed to parse update response:", e);
        return;
    }

    if (response && response.ERROR) {
        showError(response.ERROR);
        return;
    }

    console.log("Update response:", response);
}

//#endregion


//#region Streaming

// Limits for the link warnings. "warnBelow" is the hard limit,
// "cautionBelow" is when the early heads-up appears.
const LINK_LIMITS = {
    rssi: {
        id: 'warnRSSI', warnBelow: -100, cautionBelow: -90,
        title: 'Signal Strength (RSSI)',
        caution:  'RSSI is getting low. The controller may be moving out of range.',
        critical: 'RSSI is below -100 dBm. The controller is too far away.'
    },
    snr: {
        id: 'warnSNR', warnBelow: 15, cautionBelow: 20,
        title: 'Signal-to-Noise Ratio (SNR)',
        caution:  'SNR is getting low. The signal environment is becoming noisy.',
        critical: 'SNR is below 15 dB. The signal is too noisy.'
    },
    lq: {
        id: 'warnLQ', warnBelow: 80, cautionBelow: 90,
        title: 'Link Quality (LQ)',
        caution:  'Link quality is dropping. Packet loss may start to appear.',
        critical: 'Link quality is below 80%. The link is poor and there is noticeable packet loss.'
    }
};

// Shows, updates, or hides a single warning banner
function setLinkWarning(limit, value, noData) {
    const el = document.getElementById(limit.id);
    if (!el) return;

    el.classList.remove('active', 'caution', 'critical');
    el.textContent = '';
    if (noData || typeof value !== 'number') return;

    let level = null;
    if (value < limit.warnBelow) level = 'critical';
    else if (value < limit.cautionBelow) level = 'caution';
    if (!level) return;

    // Bold title line, then the message (same layout as the motors arming notice)
    const title = document.createElement('strong');
    title.textContent = (level === 'critical' ? 'Warning: ' : 'Caution: ') + limit.title;
    el.appendChild(title);
    el.appendChild(document.createTextNode(limit[level]));

    el.classList.add('active', level);
}

/**
 * Checks the live link stats against LINK_LIMITS and updates the banners.
 * All three values at exactly 0 is treated as "no link data yet", so the
 * page doesn't show warnings while the receiver is disconnected.
 */
function updateLinkWarnings(linkQuality, rssi, snr) {
    const noData = linkQuality === 0 && rssi === 0 && snr === 0;
    setLinkWarning(LINK_LIMITS.rssi, rssi,        noData);
    setLinkWarning(LINK_LIMITS.snr,  snr,         noData);
    setLinkWarning(LINK_LIMITS.lq,   linkQuality, noData);
}

// Hides all link warnings (used when streaming stops)
function clearLinkWarnings() {
    Object.values(LINK_LIMITS).forEach(l => setLinkWarning(l, undefined, true));
}

const LQ_RECHECK_BELOW = 20;          // re-check status when LQ drops below this (%)
const LQ_RECHECK_INTERVAL_MS = 3000;  // minimum time between re-checks

let lastLinkRecheck = 0;
let linkRecheckInFlight = false;

/**
 * Re-fetches the receiver page from the backend and updates the Link Status
 * rows (including the Connected/Disconnected pill). Only touches telemetry,
 * not the stick inputs, so it won't overwrite anything the user is editing.
 */
async function recheckLinkStatus() {
    if (linkRecheckInFlight) return;
    linkRecheckInFlight = true;
    try {
        const data = await window.backendAPI.populateAll("GetReceiverPage");
        if (!data || data.ERROR) return;
        updateTelemetry(flattenReceiverData(data));
    } catch (err) {
        console.error("Link status re-check failed:", err);
    } finally {
        linkRecheckInFlight = false;
    }
}

function checkLinkRecheck(linkQuality) {
    if (typeof linkQuality !== 'number' || linkQuality >= LQ_RECHECK_BELOW) return;
    const now = Date.now();
    if (now - lastLinkRecheck < LQ_RECHECK_INTERVAL_MS) return;
    lastLinkRecheck = now;
    recheckLinkStatus();
}

/**
 * Handles one stream packet:
 * { name: "ReceiverValues", ReceiverData: { "Link Quality", RSSI, SNR,
 *   "TX Power", Throttle, Roll, Pitch, Yaw } }
 */
function handleReceiverPacket(packet) {
    if (!packet || !packet.ReceiverData) return;
    const d = packet.ReceiverData;

    // Channel bars (CHANNELS order: Roll, Pitch, Throttle, Yaw)
    updateChannel(0, d["Roll"]);
    updateChannel(1, d["Pitch"]);
    updateChannel(2, d["Throttle"]);
    updateChannel(3, d["Yaw"]);

    // Attitude indicators
    updateAttitudeIndicators(d["Roll"], d["Pitch"], d["Yaw"]);

    // Link stats
    updateLinkInfo(d["Link Quality"], d["RSSI"], d["SNR"], d["TX Power"]);
    updateLinkWarnings(d["Link Quality"], d["RSSI"], d["SNR"]);
    checkLinkRecheck(d["Link Quality"]);
}

async function startReceiverStream() {
    window.backendAPI.onStreamData((packet) => {
        try {
            handleReceiverPacket(packet);
        } catch (err) {
            console.error("Error processing receiver stream packet:", err);
        }
    });

    console.log("Starting receiver stream...");
    const started = await window.backendAPI.startStreaming("StartReceiverStreamData");
    console.log("startStreaming result:", started);
}

async function stopReceiverStream() {
    window.backendAPI.offStreamData();
    console.log("Stopping receiver stream...");
    const stopped = await window.backendAPI.stopStreaming();
    console.log("stopStreaming result:", stopped);
    resetChannels();
    clearLinkWarnings();
}

//#endregion

document.addEventListener("DOMContentLoaded", async () => {
    try {
        await refreshBackendStatus();
        attachUpdateListeners();
        await startReceiverStream();
    } catch (err) {
        console.error("Error during DOMContentLoaded setup:", err);
    }
});

window.addEventListener("pagehide", stopReceiverStream);
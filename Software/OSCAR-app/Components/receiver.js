function syncRssiChannelDimming() {
    const toggle = document.getElementById('rssiToggle');
    const row = document.getElementById('rssiChannelRow');

    if (!toggle || !row) return;

    row.classList.toggle('disabled', !toggle.checked);
}

// Fires when the user manually flips the switch. (Sending the change to the
// backend is handled separately by attachUpdateListeners via this element's
// data-setting/data-cmd-on/data-cmd-off attributes.)
document.getElementById('rssiToggle')?.addEventListener('change', syncRssiChannelDimming);


/* --------------UI Functionalities -------------- */

//#region Channel Definitions

//Static config for each RC channel
const CHANNELS = [
    { label: 'Roll   (AIL)', color: '#FF9F68', value: 1500 },
    { label: 'Pitch  (ELE)', color: '#3B82F6', value: 1500 },
    { label: 'Throttle',     color: '#3DDC97', value: 1000 },
    { label: 'Yaw    (RUD)', color: '#c084fc', value: 1500 },
    // { label: 'AUX 1',        color: '#3DDC97', value: 1000 },
    // { label: 'AUX 2',        color: '#3DDC97', value: 1000 },
    // { label: 'AUX 3',        color: '#3DDC97', value: 1000 },
    // { label: 'AUX 4',        color: '#3DDC97', value: 1000 },
];

//#endregion


//#region Channel Bar Rendering

// Build channel bars on page load
const grid = document.getElementById('channelGrid');
CHANNELS.forEach((ch, i) => {
    const pct = ((ch.value - 1000) / 1000) * 100;
    grid.innerHTML += `
        <div class="channel-row">
            <div class="channel-label-row">
                <span>${ch.label}</span>
                <span id="chVal${i}">${ch.value}</span>
            </div>
            <div class="channel-track">
                <div class="channel-fill" id="chFill${i}" style="width:${pct}%; background:${ch.color};"></div>
            </div>
        </div>`;
});

/**
 * Updates a single channels fill bar and numeric label
 * @param {number} i - Channel index 
 * @param {number} val - New value in microseconds
 */
function updateChannel(i, val) {
    const pct = Math.max(0, Math.min(100, ((val - 1000) / 1000) * 100));
    document.getElementById('chFill' + i).style.width  = pct + '%';
    document.getElementById('chVal'  + i).textContent  = val;
}

/**
 * Resets all channel bars and indicators back to default values
 *  when simulation is stopped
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
 * Writes telemetry value into every DOM element that declares a
 * [data-telemetry] attribute whose key matches a property in 'flat'
 * @param {Object|null} flat
 */
function updateTelemetry(flat) {
    if (!flat) return;
    document.querySelectorAll("[data-telemetry]").forEach(el => {
        const key = el.dataset.telemetry;
        if (flat[key] === undefined) return;
        el.textContent = flat[key];
    });

    // Reflect connection state on the status pill
    if (flat.linkConnected !== undefined) {
        const connected = flat.linkConnected === 1 || flat.linkConnected === '1' || flat.linkConnected === true;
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
    return function(...args) {
        clearTimeout(timer);
        timer = setTimeout(() => fn.apply(this, args), delay);
    };
}

/**
 * Converts the nested receiver-page response object from the backend into a
 * flat key/value map that can be fed directly to populateSettings/updateTelemetry
 * @param {Object} data - Raw response from the GetReceiverPage backend call
 * @returns {Object} flat - Flattened settings/telemetry map
 */
function flattenReceiverData(data) {
    const flat = {};

    // Communication / Serial protocol (read-only, FW-reported)
    const commProtocol = data["Communication Protocol"];
    if (commProtocol) flat.communicationProtocol = Object.values(commProtocol)[0];

    const serialProtocol = data["Serial Protocol"];
    if (serialProtocol) flat.serialProtocol = Object.values(serialProtocol)[0];

    // RSSI block
    const rssi = data["RSSI"];
    if (rssi) {
        flat.rssiEnabled = Object.values(rssi["Analog RSSI Input"])[0];
        flat.rssiChannel = Object.values(rssi["RSSI Channel"])[0];
    }

    // Stick settings
    const sticks = data["Stick Settings"];
    if (sticks) {
        flat.stickMin    = sticks["Min"];
        flat.stickCenter = sticks["Center"];
        flat.stickMax    = sticks["Max"];
    }

    // Live link status/telemetry
    const link = data["Link Status"];
    if (link) {
        flat.linkConnected = Object.values(link["Connected"]     || {})[0];
        flat.linkProtocol  = Object.values(link["Protocol"]      || {})[0];
        flat.linkQuality   = Object.values(link["Link Quality"]  || {})[0];
        flat.linkRSSI      = Object.values(link["RSSI"]          || {})[0];
        flat.linkSNR       = Object.values(link["SNR"]           || {})[0];
        flat.linkTXPower   = Object.values(link["TX Power"]      || {})[0];
    }

    return flat;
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

        const value = flat[key];

        if (el.type === "checkbox") {
            el.checked = value === 1 || value === "1" || value === true;
        } else if (el.tagName === "SELECT") {
            el.value = String(value);
        } else if (el.tagName === "SPAN") {
            el.textContent = String(value);
        } else {
            //Clamp numeric inputs to their min/max bounds
            const min = el.min != "" ? Number(el.min) : -Infinity;
            const max = el.max != "" ? Number(el.max) : Infinity;
            let safeValue = Number(value);

            if (safeValue < min) safeValue = min;
            if (safeValue > max) safeValue = max;
            el.value = String(safeValue);
        }

        //Cache the written value for sendUpdate
        el.dataset.lastValue = String(value);
    });

    // Keep the RSSI channel row's dimmed state in sync with the toggle.
    // Reads the checkbox's own .checked (set above, in the loop) rather than
    // re-deriving from raw flat data, so it can never disagree with the toggle.
    syncRssiChannelDimming();
}

/**
 * Fetches the full receiver-page state from backend and refreshes the UI
 */
async function refreshBackendStatus() {
    if (!window.backendAPI) {
        console.error("Backend API not available!");
        return;
    }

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
    updateTelemetry(flat);
}

/**
 * Sends a single setting change to the backend if the value has actually changed.
 * Uses data-cmd / data-cmd-on / data-cmd-off attributes on the element to determine
 * which backend command to invoke.
 * @param {HTMLElement} element - The data-setting element that was modified
 */
async function sendUpdate(element) {
    const settingKey = element.dataset.setting;
    let newValue = element.type === "checkbox" ? (element.checked ? "1" : "0") : element.value;

    //Skip if the value hasn't actually changed
    if (element.dataset.lastValue === newValue) return;
    element.dataset.lastValue = newValue;

    const cmdOn  = element.dataset.cmdOn;
    const cmdOff = element.dataset.cmdOff;
    const cmd    = element.dataset.cmd;

    //Resolve the correct command from the toggles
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

    //Parse the JSON response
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

document.addEventListener("DOMContentLoaded", () => {
    syncRssiChannelDimming();
    refreshBackendStatus();
    attachUpdateListeners();
});
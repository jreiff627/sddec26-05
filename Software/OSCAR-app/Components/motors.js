// Enable / disable motors
const motorEnableToggle = document.getElementById('SetMotorControlEnable');
const motorStatus = document.getElementById('motorStatus');
const sliderArea = document.getElementById('sliderArea');

// Value sent to the firmware for "zero output". The sliders can't go below 48,
// so the UI shows 48 but 0 is what gets sent.
const MOTOR_OFF_VALUE = 0;

const MOTOR_SLIDERS = [
    { id: 'SetMotorOneThrottle',   valId: 'val1' },
    { id: 'SetMotorTwoThrottle',   valId: 'val2' },
    { id: 'SetMotorThreeThrottle', valId: 'val3' },
    { id: 'SetMotorFourThrottle',  valId: 'val4' },
    { id: 'masterMotor',           valId: 'valMaster' },
];

motorEnableToggle.addEventListener('change', async () => {
    const on = motorEnableToggle.checked;
    motorStatus.textContent = on ? 'ON' : 'OFF';
    motorStatus.classList.toggle('on', on);
    sliderArea.classList.toggle('sliders-disabled', !on);

    // Zero the outputs and send motor stop BEFORE control is disabled
    if (!on) await stopAndResetMotors();

    await sendUpdate(motorEnableToggle);
});

/**
 * Resets all sliders to minimum, sends zero throttle to every motor,
 * then turns MOTOR_STOP on.
 */
async function stopAndResetMotors() {
    // UI back to minimum
    MOTOR_SLIDERS.forEach(({ id, valId }) => {
        const s = document.getElementById(id);
        s.value = s.min;
        document.getElementById(valId).textContent = s.min;
    });

    // Zero the outputs on the flight controller
    for (const { id } of MOTOR_SLIDERS) {
        const s = document.getElementById(id);
        await sendMotorCommand(s.dataset.cmd || s.id, MOTOR_OFF_VALUE);
        s.dataset.lastValue = String(MOTOR_OFF_VALUE);
    }

    // Motor stop
    const motorStopEl = document.querySelector('[data-setting="motorStop"]');
    if (motorStopEl) {
        motorStopEl.checked = true;
        await sendUpdate(motorStopEl);
    }
}

/** Sends one command and shows any backend error. Returns true on success. */
async function sendMotorCommand(command, value) {
    const raw = await window.backendAPI.updateValue(command, String(value));
    let response;
    try {
        response = raw ? (typeof raw === 'string' ? JSON.parse(raw) : raw) : null;
    } catch (e) {
        console.error("Failed to parse update response:", e);
        return false;
    }
    if (response && response.ERROR) {
        showError(response.ERROR);
        return false;
    }
    return true;
}

// Swap the diagram arrows to match the reverse toggle
const quadDiagram = document.getElementById('quadDiagram');
const reverseToggle = document.getElementById('SetMotorsRevered');

function updateDirectionDiagram() {
    quadDiagram.classList.toggle('reversed', reverseToggle.checked);
}
reverseToggle.addEventListener('change', updateDirectionDiagram);
updateDirectionDiagram();


/* --------------UI Functionalities -------------- */

//#region Slider Functionality UI Section

// Auto-disable Motor Stop when any throttle is adjusted
function disableMotorStopIfNeeded() {
    const motorStopEl = document.querySelector('[data-setting="motorStop"]');
    if (!motorStopEl) return;

    // Only act if Motor Stop is currently ON
    if (!motorStopEl.checked) return;

    motorStopEl.checked = false;
    // Fire the backend update through your existing sendUpdate path
    sendUpdate(motorStopEl);
}

// Enables live redouts from the sliders
function bindSlider(sliderId, valId) {
    const slider = document.getElementById(sliderId);
    const label = document.getElementById(valId);
    if (!slider || !label) {
        console.error(`bindSlider: could not find #${sliderId} or #${valId}`);
        return;
    }
    slider.addEventListener('input', () => { label.textContent = slider.value; });
}

// Binds the sliders to 
bindSlider('SetMotorOneThrottle', 'val1');
bindSlider('SetMotorTwoThrottle', 'val2');
bindSlider('SetMotorThreeThrottle', 'val3');
bindSlider('SetMotorFourThrottle', 'val4');
bindSlider('masterMotor', 'valMaster');

['SetMotorOneThrottle', 'SetMotorTwoThrottle', 'SetMotorThreeThrottle', 'SetMotorFourThrottle'].forEach(id => {
    document.getElementById(id).addEventListener('input', disableMotorStopIfNeeded);
});

// Drives all individual sliders
document.getElementById('masterMotor').addEventListener('input', function () {
    disableMotorStopIfNeeded();
    ['SetMotorOneThrottle', 'SetMotorTwoThrottle', 'SetMotorThreeThrottle', 'SetMotorFourThrottle'].forEach((id, i) => {
        document.getElementById(id).value = this.value;
        document.getElementById('val' + (i + 1)).textContent = this.value;
    });
});


//#endregion


// //#region Telemtry Graph UI Section

// //Line colors and configurations
// const MOTOR_COLORS = ['#3DDC97', '#3B82F6', '#FF9F68', '#c084fc'];
// const MAX_POINTS   = 120;
// const METRIC_CONFIG = {
//   rpm:     { label: 'RPM',  min: 0, max: 10000 },
//   current: { label: 'A',    min: 0, max: 30    },
//   temp:    { label: '°C',   min: 0, max: 120   },
// };

// const telemetryData = [
//   Array(MAX_POINTS).fill(0),
//   Array(MAX_POINTS).fill(0),
//   Array(MAX_POINTS).fill(0),
//   Array(MAX_POINTS).fill(0),
// ];

// let hasRealData  = false;
// let currentMetric = 'rpm';


// //Graph layout
// const canvas      = document.getElementById('telemetryCanvas');
// const ctx         = canvas.getContext('2d');
// const overlay     = document.getElementById('telemetryOverlay');
// const liveEl      = document.getElementById('liveIndicator');
// const liveLabel   = liveEl.querySelector('.live-label');
// const yAxisEl     = document.getElementById('yAxis');
// const metricSel   = document.getElementById('telemetryMetric');
// const resetBtn    = document.getElementById('telemetryResetBtn');

// /**
//  * Allows for auto resizing depending on screen size
//  */
// function resizeCanvas() {
//   const rect = canvas.getBoundingClientRect();
//   canvas.width  = rect.width  * devicePixelRatio;
//   canvas.height = rect.height * devicePixelRatio;
//   ctx.scale(devicePixelRatio, devicePixelRatio);
// }

// /**
//  * Builds the Y axis
//  */
// function buildYAxis() {
//   const cfg   = METRIC_CONFIG[currentMetric];
//   const ticks = 5;
//   yAxisEl.innerHTML = '';

//   //Configures ticks on y axis
//   for (let i = ticks; i >= 0; i--) {
//     const val  = Math.round(cfg.min + (cfg.max - cfg.min) * (i / ticks));
//     const span = document.createElement('span');
//     span.textContent = val;
//     yAxisEl.appendChild(span);
//   }
// }

// /**
//  * Draws the actual chart
//  */
// function drawChart() {
//   const cfg    = METRIC_CONFIG[currentMetric];
//   const W      = canvas.getBoundingClientRect().width;
//   const H      = canvas.getBoundingClientRect().height;
//   const points = MAX_POINTS;

//   ctx.clearRect(0, 0, W, H);

//   ctx.strokeStyle = 'rgba(255,255,255,0.06)';
//   ctx.lineWidth   = 1;
//   const gridLines = 5;
//   for (let i = 0; i <= gridLines; i++) {
//     const y = H * (i / gridLines);
//     ctx.beginPath();
//     ctx.moveTo(0, y);
//     ctx.lineTo(W, y);
//     ctx.stroke();
//   }

//   //Will eventually populate data here. Pretty sure we need data
//     //streaming for this to show actually useful information
//   telemetryData.forEach((data, motorIdx) => {
//     ctx.strokeStyle = MOTOR_COLORS[motorIdx];
//     ctx.lineWidth   = 1.5;
//     ctx.beginPath();

//     data.forEach((val, i) => {
//       const x = (i / (points - 1)) * W;
//       const y = H - ((val - cfg.min) / (cfg.max - cfg.min)) * H;
//       if (i === 0) ctx.moveTo(x, y);
//       else         ctx.lineTo(x, y);
//     });

//     ctx.stroke();
//   });
// }

// /**
//  * Sets up canvas
//  */
// function tick() {
//   resizeCanvas();
//   drawChart();
//   requestAnimationFrame(tick);
// }

// //#endregion


/* --------------Backend Connection Functionalities--------------*/

//#region Backend Connection

/**
 * Receivers a telemtry packet from the c module and appends the values
 * for the currently selected metric to their respective channel buffers.
 * @param {Object} packet - Keyed by metric name
 */
window.pushTelemetry = function (packet) {
    const values = packet[currentMetric];
    if (!values) return;

    //append each channels new value
    values.forEach((val, i) => {
        telemetryData[i].push(val);
        if (telemetryData[i].length > MAX_POINTS) telemetryData[i].shift();
    });

    //On first real data arrival, hide waiting overlay
    if (!hasRealData) {
        hasRealData = true;
        overlay.classList.add('hidden');
        liveEl.classList.add('active');
        liveLabel.textContent = 'LIVE';
    }
};

// //Re-build the Y-axis scale when the user switches the displayed metric
// metricSel.addEventListener('change', () => {
//   currentMetric = metricSel.value;
//   buildYAxis();
// });

// //Clear all channel buffers and return char to its not data waiting state
// resetBtn.addEventListener('click', () => {
//   telemetryData.forEach((arr, i) => { telemetryData[i] = Array(MAX_POINTS).fill(0); });
//   hasRealData = false;
//   overlay.classList.remove('hidden');
//   liveEl.classList.remove('active');
//   liveLabel.textContent = 'NO DATA';
// });

// buildYAxis();
// requestAnimationFrame(tick);

/**
 * Writes telemtry value into every DOM element that declares a 
 * [data-telemtry] attribute whose key matchs a property in 'flat'
 * @param {Object|null} flat 
 */
function updateTelemetry(flat) {
    if (!flat) return;
    document.querySelectorAll("[data-telemetry]").forEach(el => {
        const key = el.dataset.telemetry;
        if (flat[key] === undefined) return;
        el.textContent = flat[key];
    });
}

/**
 * Attaches debounced input/changes listeners to all data-telemtry elements
 * (except the mastor motor control)
 */
function attachUpdateListeners() {
    document.querySelectorAll("[data-setting]:not([data-cache-only]):not([data-custom-send])").forEach(el => {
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

// Returns the first value of a { "description": value } wrapper, or undefined
function firstValue(obj) {
    if (obj === undefined || obj === null) return undefined;
    if (typeof obj !== "object") return obj;
    return Object.values(obj)[0];
}

function flattenMotorData(data) {
    const flat = {};
    const set = (key, val) => { if (val !== undefined) flat[key] = val; };

    set("motorDirection", firstValue(data["Motor Direction"]));

    const esc = data["ESC / Motor Features"];
    if (esc) {
        set("escProtocol",        firstValue(esc["ESC Protocol"]));
        set("motorStop",          firstValue(esc["Motor Stop"]));
        set("escSensor",          firstValue(esc["Separate Telemetry Wire"]));
        set("biDirectionalDshot", firstValue(esc["Bidirectional DShot"]));
        set("motorPoles",         firstValue(esc["Motor Poles"]));
        set("motorIdle",          esc["Motor Idle Percentage"]);
    }

    set("SetMotorControlEnable", firstValue(data["Motor Control Enable"]));

    const outputs = data["Motor Outputs"];
    if (outputs) {
        const vals = Object.values(outputs);
        set("motor1", vals[0]);
        set("motor2", vals[1]);
        set("motor3", vals[2]);
        set("motor4", vals[3]);
        set("masterMotor", vals[4]);
    }

    return flat;
}

/**
 * Pupulates every data-setting UI element with the matching value from flat.
 * Numberic inputs are clamped to their declared min/max attributes
 * Stores each written value in data-last-value to enable checking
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
            el.checked = value === 1;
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
}

/**
 * Fetches the full motor-page state from backend and refeshes
 */
async function refreshBackendStatus() {
    if (!window.backendAPI) {
        console.error("Backend API not available!");
        return;
    }

    await restoreCachedConfiguration();
    const data = await window.backendAPI.populateAll("GetMotorPage");
    if (!data) {
        showError();
        return;
    }

    if (data.ERROR) {
        showError(data.ERROR);
        return;
    }
    if (typeof data !== "object" || Array.isArray(data) ||
        !["Motor Direction", "ESC / Motor Features", "Motor Control Enable", "Motor Outputs"]
            .some(key => data[key] !== undefined)) {
        showError("Unexpected response from backend");
        return;
    }

    const flat = flattenMotorData(data);
    populateSettings(flat);
    await seedUncachedSettings(flat);
    await restoreCachedConfiguration();
    updateTelemetry(flat);
    updateDirectionDiagram();
}

/**
 * Sends a single setting change to the backend if the value has actually changed
 * Used data-cmd / data-cmd-on / data-cmd-off atrributes on the element to determine
 * which backend command to invoke
 * @param {HTMLElement} element - The data-setting element that was modified
 */
async function sendUpdate(element) {
    const settingKey = element.dataset.setting;
    let newValue = element.type === "checkbox" ? (element.checked ? "1" : "0") : element.value;

    //Skip if the values hasn't actually changed
    if (element.dataset.lastValue === newValue) return;
    element.dataset.lastValue = newValue;

    const cmdOn = element.dataset.cmdOn;
    const cmdOff = element.dataset.cmdOff;
    const cmd = element.dataset.cmd;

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

    if ((command === "motorIdle" || command === "SetMotorIdle") && element.type !== "checkbox") {
        newValue = String(Number(newValue));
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
    refreshBackendStatus();
    attachUpdateListeners();
});
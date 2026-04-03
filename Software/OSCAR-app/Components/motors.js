// Enable / disable motors
// const motorEnableToggle = document.getElementById('SetMotorControlEnable');
// const motorStatus       = document.getElementById('motorStatus');
// const sliderArea        = document.getElementById('sliderArea');

// motorEnableToggle.addEventListener('change', () => {
//   const on = motorEnableToggle.checked;
//   motorStatus.textContent = on ? 'ON' : 'OFF';
//   motorStatus.classList.toggle('on', on);
//   sliderArea.classList.toggle('sliders-disabled', !on);
// });


/* --------------UI Functionalities -------------- */

//#region Slider Functionality UI Section

// Enables live redouts from the sliders
function bindSlider(sliderId, valId) {
  const slider = document.getElementById(sliderId);
  const label  = document.getElementById(valId);
  if (!slider || !label) {
    console.error(`bindSlider: could not find #${sliderId} or #${valId}`);
    return;
  }
  slider.addEventListener('input', () => { label.textContent = slider.value; });
}

// Binds the sliders to 
bindSlider('SetMotorOneThrottle',   'val1');
bindSlider('SetMotorTwoThrottle',   'val2');
bindSlider('SetMotorThreeThrottle', 'val3');
bindSlider('SetMotorFourThrottle',  'val4');
bindSlider('masterMotor',           'valMaster');

// Drives all individual sliders
document.getElementById('masterMotor').addEventListener('input', function () {
  ['SetMotorOneThrottle', 'SetMotorTwoThrottle', 'SetMotorThreeThrottle', 'SetMotorFourThrottle'].forEach((id, i) => {
    document.getElementById(id).value = this.value;
    document.getElementById('val' + (i + 1)).textContent = this.value;
  });
});

//#endregion


//#region Telemtry Graph UI Section

//Line colors and configurations
const MOTOR_COLORS = ['#3DDC97', '#3B82F6', '#FF9F68', '#c084fc'];
const MAX_POINTS   = 120;
const METRIC_CONFIG = {
  rpm:     { label: 'RPM',  min: 0, max: 10000 },
  current: { label: 'A',    min: 0, max: 30    },
  temp:    { label: '°C',   min: 0, max: 120   },
};

const telemetryData = [
  Array(MAX_POINTS).fill(0),
  Array(MAX_POINTS).fill(0),
  Array(MAX_POINTS).fill(0),
  Array(MAX_POINTS).fill(0),
];

let hasRealData  = false;
let currentMetric = 'rpm';


//Graph layout
const canvas      = document.getElementById('telemetryCanvas');
const ctx         = canvas.getContext('2d');
const overlay     = document.getElementById('telemetryOverlay');
const liveEl      = document.getElementById('liveIndicator');
const liveLabel   = liveEl.querySelector('.live-label');
const yAxisEl     = document.getElementById('yAxis');
const metricSel   = document.getElementById('telemetryMetric');
const resetBtn    = document.getElementById('telemetryResetBtn');

/**
 * Allows for auto resizing depending on screen size
 */
function resizeCanvas() {
  const rect = canvas.getBoundingClientRect();
  canvas.width  = rect.width  * devicePixelRatio;
  canvas.height = rect.height * devicePixelRatio;
  ctx.scale(devicePixelRatio, devicePixelRatio);
}

/**
 * Builds the Y axis
 */
function buildYAxis() {
  const cfg   = METRIC_CONFIG[currentMetric];
  const ticks = 5;
  yAxisEl.innerHTML = '';

  //Configures ticks on y axis
  for (let i = ticks; i >= 0; i--) {
    const val  = Math.round(cfg.min + (cfg.max - cfg.min) * (i / ticks));
    const span = document.createElement('span');
    span.textContent = val;
    yAxisEl.appendChild(span);
  }
}

/**
 * Draws the actual chart
 */
function drawChart() {
  const cfg    = METRIC_CONFIG[currentMetric];
  const W      = canvas.getBoundingClientRect().width;
  const H      = canvas.getBoundingClientRect().height;
  const points = MAX_POINTS;

  ctx.clearRect(0, 0, W, H);

  ctx.strokeStyle = 'rgba(255,255,255,0.06)';
  ctx.lineWidth   = 1;
  const gridLines = 5;
  for (let i = 0; i <= gridLines; i++) {
    const y = H * (i / gridLines);
    ctx.beginPath();
    ctx.moveTo(0, y);
    ctx.lineTo(W, y);
    ctx.stroke();
  }

  //Will eventually populate data here. Pretty sure we need data
    //streaming for this to show actually useful information
  telemetryData.forEach((data, motorIdx) => {
    ctx.strokeStyle = MOTOR_COLORS[motorIdx];
    ctx.lineWidth   = 1.5;
    ctx.beginPath();

    data.forEach((val, i) => {
      const x = (i / (points - 1)) * W;
      const y = H - ((val - cfg.min) / (cfg.max - cfg.min)) * H;
      if (i === 0) ctx.moveTo(x, y);
      else         ctx.lineTo(x, y);
    });

    ctx.stroke();
  });
}

/**
 * Sets up canvas
 */
function tick() {
  resizeCanvas();
  drawChart();
  requestAnimationFrame(tick);
}

//#endregion


/* --------------Backend Connection Functionalities--------------*/

//#region
window.pushTelemetry = function(packet) {
  const values = packet[currentMetric];
  if (!values) return;

  values.forEach((val, i) => {
    telemetryData[i].push(val);
    if (telemetryData[i].length > MAX_POINTS) telemetryData[i].shift();
  });

  if (!hasRealData) {
    hasRealData = true;
    overlay.classList.add('hidden');
    liveEl.classList.add('active');
    liveLabel.textContent = 'LIVE';
  }
};

metricSel.addEventListener('change', () => {
  currentMetric = metricSel.value;
  buildYAxis();
});

resetBtn.addEventListener('click', () => {
  telemetryData.forEach((arr, i) => { telemetryData[i] = Array(MAX_POINTS).fill(0); });
  hasRealData = false;
  overlay.classList.remove('hidden');
  liveEl.classList.remove('active');
  liveLabel.textContent = 'NO DATA';
});

buildYAxis();
requestAnimationFrame(tick);


function updateTelemetry(flat) {
    if (!flat) return;
    document.querySelectorAll("[data-telemetry]").forEach(el => {
        const key = el.dataset.telemetry;
        if (flat[key] === undefined) return;
        el.textContent = flat[key];
    });
}

function attachUpdateListeners() {
    document.querySelectorAll("[data-setting]").forEach(el => {
        if (el.id === "masterMotor") return;
        const eventType = (el.type === "checkbox" || el.tagName === "SELECT") ? "change" : "input";
        const debouncedSend = debounce(() => sendUpdate(el), 300);
        el.addEventListener(eventType, debouncedSend);
    });
}

function debounce(fn, delay) {
    let timer = null;
    return function(...args) {
        clearTimeout(timer);
        timer = setTimeout(() => fn.apply(this, args), delay);
    };
}

function flattenMotorData(data) {
    const flat = {};

    const motorDir = data["Motor Direction"];
    if (motorDir) flat.motorDirection = Object.values(motorDir)[0];

    const esc = data["ESC / Motor Features"];
    if (esc) {
        flat.escProtocol        = Object.values(esc["ESC Protocol"]       )[0];
        flat.motorStop          = Object.values(esc["Motor Stop"]          )[0];
        flat.escSensor          = Object.values(esc["Separate Telemetry Wire"])[0];
        flat.biDirectionalDshot = Object.values(esc["Bidirectional DShot"] )[0];
        flat.motorPoles         = Object.values(esc["Motor Poles"]         )[0];
        flat.motorIdle          = Object.values(esc["Motor Idle"]          )[0];
    }

    const motorCtrl = data["Motor Control Enable"];
    if (motorCtrl) flat.motorControlEnable = Object.values(motorCtrl)[0];

    const outputs = data["Motor Outputs"];
    if (outputs) {
        const vals = Object.values(outputs);
        flat.motor1      = vals[0];
        flat.motor2      = vals[1];
        flat.motor3      = vals[2];
        flat.motor4      = vals[3];
        flat.masterMotor = vals[4];
    }

    return flat;
}

function populateSettings(flat) {
    if (!flat) return;
    document.querySelectorAll("[data-setting]").forEach(el => {
        const key = el.dataset.setting;
        if (flat[key] === undefined) return;

        const value = flat[key];

        if (el.type === "checkbox") {
            el.checked = value === 1;
        } else if (el.tagName === "SELECT") {
            el.value = String(value);
        } else {
            //el.value = String(value);
            const min = el.min != "" ? Number(el.min) : -Infinity;
            const max = el.max != "" ? Number(el.max) : Infinity;
            let safeValue = Number(value);

            if(safeValue < min) safeValue = min;
            if(safeValue > max) safeValue = max;
            el.value = String(safeValue);
        }

        el.dataset.lastValue = String(value);
    });
}

async function refreshBackendStatus() {
    if (!window.backendAPI) {
        console.error("Backend API not available!");
        return;
    }

    const data = await window.backendAPI.populateAll("GetMotorPage");
    if (!data) return;

    if (data.ERROR) {
        showError(data.ERROR);
        return;
    }

    const flat = flattenMotorData(data);
    populateSettings(flat);
    updateTelemetry(flat);
}

async function sendUpdate(element) {
    const settingKey = element.dataset.setting;
    const newValue   = element.type === "checkbox" ? (element.checked ? "1" : "0") : element.value;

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
    } else {
        console.warn("No command mapped for setting:", settingKey);
        return;
    }

    console.log("Sending command:", command, "value:", newValue);

    const raw = await window.backendAPI.updateValue(command, newValue);
    console.log("Raw response:", raw);

    let response;
    try {
        response = raw ? JSON.parse(raw) : null;
    } catch(e) {
        console.error("Failed to parse update response:", e);
        return;
    }

    if (response && response.ERROR) {
        showError(response.ERROR);
        return;
    }

    console.log("Update response:", response);
}

document.addEventListener("DOMContentLoaded", () => {
  refreshBackendStatus();
  attachUpdateListeners();
});
// Enable / disable motors
const motorEnableToggle = document.getElementById('motorEnable');
const motorStatus       = document.getElementById('motorStatus');
const sliderArea        = document.getElementById('sliderArea');

motorEnableToggle.addEventListener('change', () => {
  const on = motorEnableToggle.checked;
  motorStatus.textContent = on ? 'ON' : 'OFF';
  motorStatus.classList.toggle('on', on);
  sliderArea.classList.toggle('sliders-disabled', !on);
});

// Live readouts
function bindSlider(sliderId, valId) {
  const slider = document.getElementById(sliderId);
  const label  = document.getElementById(valId);
  slider.addEventListener('input', () => { label.textContent = slider.value; });
}

bindSlider('motor1',      'val1');
bindSlider('motor2',      'val2');
bindSlider('motor3',      'val3');
bindSlider('motor4',      'val4');
bindSlider('masterMotor', 'valMaster');

// Drives all individual sliders
document.getElementById('masterMotor').addEventListener('input', function () {
  ['motor1', 'motor2', 'motor3', 'motor4'].forEach(id => {
    document.getElementById(id).value = this.value;
    document.getElementById('val' + id.replace('motor', '')).textContent = this.value;
  });
});



/** TELEMETRY GRAPH */

const MOTOR_COLORS = ['#3DDC97', '#3B82F6', '#FF9F68', '#c084fc'];
const MAX_POINTS   = 120;   // how many data points to keep (scrolling window)

// Metric config: label shown on y-axis, min/max range for scale
const METRIC_CONFIG = {
  rpm:     { label: 'RPM',  min: 0, max: 10000 },
  current: { label: 'A',    min: 0, max: 30    },
  temp:    { label: '°C',   min: 0, max: 120   },
};

// Each motor gets its own ring buffer of data points
const telemetryData = [
  Array(MAX_POINTS).fill(0),
  Array(MAX_POINTS).fill(0),
  Array(MAX_POINTS).fill(0),
  Array(MAX_POINTS).fill(0),
];

let hasRealData  = false;  // flip to true when real serial data arrives
let currentMetric = 'rpm';

const canvas      = document.getElementById('telemetryCanvas');
const ctx         = canvas.getContext('2d');
const overlay     = document.getElementById('telemetryOverlay');
const liveEl      = document.getElementById('liveIndicator');
const liveLabel   = liveEl.querySelector('.live-label');
const yAxisEl     = document.getElementById('yAxis');
const metricSel   = document.getElementById('telemetryMetric');
const resetBtn    = document.getElementById('telemetryResetBtn');

// Resize canvas to its CSS pixel size
function resizeCanvas() {
  const rect = canvas.getBoundingClientRect();
  canvas.width  = rect.width  * devicePixelRatio;
  canvas.height = rect.height * devicePixelRatio;
  ctx.scale(devicePixelRatio, devicePixelRatio);
}

// Build y-axis tick labels
function buildYAxis() {
  const cfg   = METRIC_CONFIG[currentMetric];
  const ticks = 5;
  yAxisEl.innerHTML = '';
  for (let i = ticks; i >= 0; i--) {
    const val  = Math.round(cfg.min + (cfg.max - cfg.min) * (i / ticks));
    const span = document.createElement('span');
    span.textContent = val;
    yAxisEl.appendChild(span);
  }
}

// Draw the chart 
function drawChart() {
  const cfg    = METRIC_CONFIG[currentMetric];
  const W      = canvas.getBoundingClientRect().width;
  const H      = canvas.getBoundingClientRect().height;
  const points = MAX_POINTS;

  ctx.clearRect(0, 0, W, H);

  // Grid lines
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

  // Motor lines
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

// Animation loop to draw lines
function tick() {
  resizeCanvas();
  drawChart();
  requestAnimationFrame(tick);
}


// Will hook up properly if we end up doing streaming motors/ESC data
//   pushTelemetry({ rpm: [m1,m2,m3,m4], current: [...], temp: [...] })
//   Each array has 4 values, one per motor.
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

// Metric selector
metricSel.addEventListener('change', () => {
  currentMetric = metricSel.value;
  buildYAxis();
});

// Reset button
resetBtn.addEventListener('click', () => {
  telemetryData.forEach((arr, i) => { telemetryData[i] = Array(MAX_POINTS).fill(0); });
  hasRealData = false;
  overlay.classList.remove('hidden');
  liveEl.classList.remove('active');
  liveLabel.textContent = 'NO DATA';
});

// Init 
buildYAxis();
requestAnimationFrame(tick);
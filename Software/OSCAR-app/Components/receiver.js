//#region Channel Definitions

//Static config for each RC channel
const CHANNELS = [
    { label: 'Roll   (AIL)', color: '#FF9F68', value: 1500 },
    { label: 'Pitch  (ELE)', color: '#3B82F6', value: 1500 },
    { label: 'Throttle',     color: '#3DDC97', value: 1000 },
    { label: 'Yaw    (RUD)', color: '#c084fc', value: 1500 },
    { label: 'AUX 1',        color: '#3DDC97', value: 1000 },
    { label: 'AUX 2',        color: '#3DDC97', value: 1000 },
    { label: 'AUX 3',        color: '#3DDC97', value: 1000 },
    { label: 'AUX 4',        color: '#3DDC97', value: 1000 },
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


//#region Simulation

//  Simulation Variables
let simRunning = false;
let simTimer   = null;
let simTime    = 0; //Accumulate time in seconds

/**
 * Starts or stops the simulation. Resets channel values when stopped
 */
function toggleSimulation() {
    simRunning = !simRunning;
    document.getElementById('simBtn').textContent = simRunning ? '■ Stop' : '▶ Simulate';
    if (simRunning) {
        simTimer = setInterval(tick, 50);
    } else {
        clearInterval(simTimer);
        resetChannels();
    }
}

/**
 * Advances the simulation by one tick (50ms)
 * Computers new channel value using independent sine requencies 
 *  per axis to produce varied, realistic-looking motion.
 * Also derives roll/pitch/yaw display angles from te channel values
 */
function tick() {
    simTime += 0.05;
    const vals = [
        1500 + Math.round(Math.sin(simTime * 0.9) * 450),          // Roll
        1500 + Math.round(Math.sin(simTime * 0.6) * 350),          // Pitch
        1000 + Math.round((Math.sin(simTime * 0.4) + 1) / 2 * 800), // Throttle
        1500 + Math.round(Math.sin(simTime * 1.1) * 400),          // Yaw
        1000, 2000, 1000, 1500                                       // AUX 1-4
    ];
    vals.forEach((v, i) => updateChannel(i, v));

    // Update attitude indicators
    const roll  = Math.round((vals[0] - 1500) / 500 * 45);
    const pitch = Math.round((vals[1] - 1500) / 500 * 45);
    const yaw   = Math.round((vals[3] - 1500) / 500 * 90);

    document.getElementById('attRoll').textContent  = roll  + '°';
    document.getElementById('attPitch').textContent = pitch + '°';
    document.getElementById('attYaw').textContent   = yaw   + '°';

    document.getElementById('rollLine').setAttribute('transform',  `rotate(${roll})`);
    document.getElementById('pitchLine').setAttribute('transform', `rotate(${pitch})`);
    document.getElementById('yawArrow').setAttribute('transform',  `rotate(${yaw})`);
}

//#endregion


//#region Protocol Selector 

// Maps each receiver protocl option to is signal strength and status
const protocolMeta = {
    serial: { badge: 'SERIAL', strength: 82, note: 'Strong signal — link quality nominal',      cls: 'strong' },
    spi:    { badge: 'SPI',    strength: 91, note: 'Excellent — integrated receiver on-board',  cls: 'strong' },
    ppm:    { badge: 'PPM',    strength: 55, note: 'Moderate — legacy single-wire protocol',    cls: 'medium' },
    pwm:    { badge: 'PWM',    strength: 38, note: 'Weak — legacy multi-wire protocol',         cls: 'weak'   },
    msp:    { badge: 'MSP',    strength: 70, note: 'Good — advanced protocol, verify config',   cls: 'medium' },
};

/**
 * updates the protocol badge, signal bar, and condition rows to felect currently
 *  selected receiver protocol on dropdown change
 */
function updateProtocol() {
    const val  = document.getElementById('receiverProtocol').value;
    const meta = protocolMeta[val];

    document.getElementById('protocolBadge').textContent = meta.badge;
    document.getElementById('signalLabel').textContent   = meta.strength + '%';
    document.getElementById('signalNote').textContent    = meta.note;

    const fill = document.getElementById('signalFill');
    fill.style.width = meta.strength + '%';
    fill.className   = 'signal-bar-fill ' + meta.cls;

    document.getElementById('serialSubRow').style.display    = (val === 'serial') ? '' : 'none';
    document.getElementById('protocolWarning').style.display = (val === 'ppm' || val === 'pwm') ? '' : 'none';
}

//#endregion


//#region RSSI Channel Toggle & Presets

/**
 * Enables or disables the RSSI channel selector row based on toggle state
 */
function toggleRSSI() {
    const on  = document.getElementById('rssiToggle').checked;
    const row = document.getElementById('rssiChannelRow');
    row.style.opacity       = on ? '1'    : '0.4';
    row.style.pointerEvents = on ? 'auto' : 'none';
}

//  Channel map presets 
const presets = {
    AETR: ['AIL', 'ELE', 'THR', 'RUD'],
    TAER: ['THR', 'AIL', 'ELE', 'RUD'],
};

/**
 * Renders the selected channel map reset as a row of CH function 
 * Called on preset dropdown change
 */
function applyPreset() {
    const val = document.getElementById('channelMapPreset').value;
    const map = presets[val];
    if (!map) return;
    const display = document.getElementById('channelMapDisplay');
    display.innerHTML = map.map((ch, i) =>
        `<div class="ch-pill">CH${i + 1} → <span>${ch}</span></div>`
    ).join('');
}

//#endregion
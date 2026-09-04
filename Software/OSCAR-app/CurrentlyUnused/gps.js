// Custom Mag Declination Modal
const customMagModal = document.getElementById('customMagModal');
const magDeclDropdown = document.getElementById('GPSMagDeclination');
const customMagInput = document.getElementById('customMagInput');
const saveMagBtn = document.getElementById('saveMagBtn');
const cancelMagBtn = document.getElementById('cancelMagBtn');
const closeModal = document.querySelector('#customMagModal .close');
const magDeclAngle = document.getElementById('magDeclAngle');
const magDeclMinutes = document.getElementById('magDeclMinutes');

let currentMagDecl = null;

// Convert decimal degrees to degrees and arcminutes
function decimalToDMS(decimal) {
    const isNegative = decimal < 0;
    const abs = Math.abs(decimal);
    const degrees = Math.floor(abs);
    const minutes = Math.round((abs - degrees) * 60);
    const sign = isNegative ? '-' : '';

    return {
        degrees: sign + degrees,
        minutes: minutes
    };
}

// Update the display of angle and arcminutes
function updateMagDisplay(value) {
    if (value === 'auto' || value === '' || value === 'Select region / value') {
        magDeclAngle.textContent = '--';
        magDeclMinutes.textContent = '--';
        return;
    }

    const decimal = parseFloat(value);
    if (!isNaN(decimal)) {
        const dms = decimalToDMS(decimal);
        magDeclAngle.textContent = dms.degrees;
        magDeclMinutes.textContent = dms.minutes;
        currentMagDecl = decimal;
    }
}

// Open modal when custom is selected
magDeclDropdown.addEventListener('change', function () {
    if (this.value === 'custom') {
        customMagInput.value = currentMagDecl || '';
        customMagInput.focus();
        customMagModal.style.display = 'flex';
    } else {
        updateMagDisplay(this.value);
    }
});

// Close modal handlers
function closeCustomMagModal() {
    customMagModal.style.display = 'none';
    // Reset dropdown if no value was entered
    if (!currentMagDecl) {
        magDeclDropdown.value = 'Select region / value';
    }
}

closeModal.addEventListener('click', closeCustomMagModal);
cancelMagBtn.addEventListener('click', closeCustomMagModal);

// Save custom value
saveMagBtn.addEventListener('click', function () {
    const value = parseFloat(customMagInput.value);

    if (isNaN(value)) {
        alert('Please enter a valid number');
        return;
    }

    if (value < -180 || value > 180) {
        alert('Declination must be between -180° and +180°');
        return;
    }

    currentMagDecl = value;
    updateMagDisplay(value);
    closeCustomMagModal();
});

// Allow Enter key to save
customMagInput.addEventListener('keypress', function (e) {
    if (e.key === 'Enter') {
        saveMagBtn.click();
    }
});

// Close modal when clicking outside of it
window.addEventListener('click', function (e) {
    if (e.target === customMagModal) {
        closeCustomMagModal();
    }
});

// GPS Signal Strength Table Management
const signalStrengthBody = document.getElementById('signalStrengthBody');

// Function to get color based on signal strength (0-100)
function getSignalColor(strength) {
    // Clamp value between 0 and 100
    const value = Math.max(0, Math.min(100, strength));

    // Red (255, 0, 0) to Green (0, 204, 85)
    const red = Math.round(255 * (1 - value / 100));
    const green = Math.round(204 * (value / 100));
    const blue = 0;

    return `rgb(${red}, ${green}, ${blue})`;
}

// Function to add a signal strength row
function addSignalRow(gnssID, satID, sigStrength, quality, status = 'locked') {
    const row = document.createElement('tr');

    const statusClass = status.toLowerCase();
    const qualityClass = quality.toLowerCase();

    // Clamp signal strength to 0-100 for display
    const clampedStrength = Math.max(0, Math.min(100, sigStrength));
    const barColor = getSignalColor(sigStrength);

    row.innerHTML = `
        <td>${gnssID}</td>
        <td>${satID}</td>
        <td>
            <div class="signal-strength-bar">
                <div class="signal-strength-fill" style="width: ${clampedStrength}%; background-color: ${barColor};"></div>
                <span class="signal-strength-text">${sigStrength}</span>
            </div>
        </td>
        <td><span class="signal-status ${statusClass}">${status}</span></td>
        <td><span class="signal-quality ${qualityClass}">${quality}</span></td>
    `;

    signalStrengthBody.appendChild(row);
}

// Function to clear all signal rows
function clearSignalRows() {
    signalStrengthBody.innerHTML = '';
}

// Function to update signals (replaces all existing rows)
function updateSignals(signals) {
    clearSignalRows();
    signals.forEach(signal => {
        addSignalRow(
            signal.gnssID,
            signal.satID,
            signal.sigStrength,
            signal.quality,
            signal.status || 'locked'
        );
    });
}

// Example: Initialize with sample data (remove or replace with actual telemetry)
const sampleSignals = [
    { gnssID: '123', satID: '01', sigStrength: 42, quality: 'good', status: 'locked' },
    { gnssID: '234', satID: '05', sigStrength: 38, quality: 'good', status: 'locked' },
    { gnssID: '345', satID: '09', sigStrength: 35, quality: 'fair', status: 'searching' },
    { gnssID: '345', satID: '09', sigStrength: 90, quality: 'fair', status: 'searching' },
];
updateSignals(sampleSignals);

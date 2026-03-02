// powerBattery.js

// Map numeric backend values to <select> options
//const sourceMap = { 5: 'adc', 6: 'esc', 7: 'external' };

function populateSettings(data) {
  if (!data) return;
  document.querySelectorAll("[data-setting]").forEach(el => {
    const key = el.dataset.setting;
    if (data[key] !== undefined) {
      el.value = String(data[key]);  // coerce number to string for selects
    }
  });
}

function updateTelemetry(data) {
  if (!data) return;
  document.querySelectorAll("[data-telemetry]").forEach(el => {
    const key = el.dataset.telemetry;
    if (data[key] !== undefined) {
      el.textContent = data[key];
    }
  });
}

function refreshBackendStatus() {
  if (!window.backendAPI) {
    console.error("Backend API not available!");
    return;
  }

  const data = window.backendAPI.populateAll("GetInitialValuesVolt");
  if (!data) return;

  // Example usage of updateValue function
  // const result = window.backendAPI.updateValue("SetVoltMeter", "3.7");
  // console.log(result);

  // VoltagePageValues contains the settings from the C backend
  populateSettings(data.VoltagePageValues);
  updateTelemetry(data.VoltagePageValues);
}

document.addEventListener("DOMContentLoaded", () => {
  refreshBackendStatus();
});

const data = window.backendAPI.populateAll("GetInitialValuesVolt");
console.log(JSON.stringify(data));
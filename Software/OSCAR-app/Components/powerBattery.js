/*
 * powerBattery.js - Power & Battery Page Renderer Script
 *
 * This script handles all UI logic for the Power & Battery page. It is
 * responsible for:
 *
 * 1. Populating the page on load by calling populateAll("GetInitialValuesVolt")
 *    via the backendAPI, which fetches current values from the hardware and
 *    fills in all the form fields and telemetry displays.
 *
 * 2. Listening for changes to form fields (inputs and selects) and sending
 *    updated values to the hardware via backendAPI.updateValue(). Each field's
 *    "data-setting" attribute is used as the command key, which maps directly
 *    to the C backend's map_command() function.
 *
 * 3. Debouncing input changes so that rapid changes (such as holding the arrow
 *    key on a number input) are batched and only the final value is sent to
 *    the hardware. This prevents flooding the serial port with requests.
 *    The debounce delay is set to 300ms.
 *
 * The backendAPI is injected by preload.js via contextBridge and communicates
 * with the hardware through the following chain:
 *    UI event -> backendAPI (preload.js) -> ipcRenderer.invoke() ->
 *    ipcMain.handle() (main.js) -> Worker Thread -> C Addon -> USB Hardware
 */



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

// Debounce helper - waits until user stops firing events for `delay` ms
function debounce(fn, delay) {
  let timer = null;
  return function(...args) {
    clearTimeout(timer);
    timer = setTimeout(() => fn.apply(this, args), delay);
  };
}

function attachUpdateListeners() {
  const fields = document.querySelectorAll("[data-setting]");

  fields.forEach(el => {
    const debouncedUpdate = debounce(sendUpdate, 300); // 300ms after last change

    if (el.tagName === "SELECT") {
      el.addEventListener("change", () => {
        debouncedUpdate(el);
      });
    }

    if (el.tagName === "INPUT") {
      el.addEventListener("change", () => {
        debouncedUpdate(el);
      });
    }
  });
}

async function sendUpdate(element) {
  const settingKey = element.dataset.setting;
  const newValue = element.value;

  if (element.dataset.lastValue === newValue) return;
  element.dataset.lastValue = newValue;

  // debounce handles the throttling
  console.log("Updating:", settingKey, "=", newValue);
  const response = await window.backendAPI.updateValue(settingKey, newValue);

  if (data.ERROR) {
    showError(data.ERROR);
    return;
  }
  
  console.log("Update response:", response);
}

async function refreshBackendStatus() {
  if (!window.backendAPI) {
    console.error("Backend API not available!");
    return;
  }

  const data = await window.backendAPI.populateAll("GetInitialValuesVolt");
  if (!data) return;

  if (data.ERROR) {
    showError(data.ERROR);
    return;
  }

  populateSettings(data.VoltagePageValues);
  updateTelemetry(data.VoltagePageValues);
}

document.addEventListener("DOMContentLoaded", () => {
  refreshBackendStatus();
  attachUpdateListeners();
});

const modal = document.getElementById("errorModal");
const span = document.getElementsByClassName("close")[0];

span.onclick = function () {
  modal.style.display = "none";
};

window.onclick = function (event) {
  if (event.target == modal) {
    modal.style.display = "none";
  }
};

function showError(message) {
  document.getElementById("errorMessage").textContent = message;
  modal.style.display = "block";
}


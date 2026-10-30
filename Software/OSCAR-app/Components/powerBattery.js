/**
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

//#region Reading and Writing Page Elements Helpers


/**
 * Sets a <select> element's value by matching agains option display text
 *  rather than option value
 * @param {HTMLSelectElement} selectEl - The dropdown to update
 * @param {string} text - The visible option text to select
 */
function setDropdownByText(selectEl, text) {
    for (let option of selectEl.options) {
        if (option.text === text) {
            selectEl.value = option.value;
            return;
        }
    }
    console.warn("No matching option for:", text, "in", selectEl.id);
}

function populateSettings(data) {
    if (!data) return;
    document.querySelectorAll("[data-setting]").forEach(el => {
        const key = el.dataset.setting;
        if (data[key] === undefined) return;
        if (el.dataset.group && (el.type === "text" || el.type === "number") &&
            !isConfigurationSettingCached(el)) return;

        if (el.tagName === "SELECT") {
            setDropdownByText(el, String(data[key]));
        } else {
            // Backend sends millivolts; the UI shows volts
            const scale = Number(el.dataset.scale) || 1;
            el.value = String(Number(data[key]) / scale);
        }
    });
}

function isTrue(v) {
    return v === true || v === "True" || v === "true";
}

function updateTelemetry(data) {
    if (!data) return;
    document.querySelectorAll("[data-telemetry]").forEach(el => {
        const key = el.dataset.telemetry;

        // "Connected" shows how many of the 2 are connected
        if (key === "PowerStateConnected") {
            const count = [data.PowerStateConnected, data.PowerStateConnected_M2]
                .filter(isTrue).length;
            el.textContent = `${count} / 2`;
            return;
        }

        if (data[key] === undefined) return;
        const value = data[key];
        if (isTrue(value)) {
            el.textContent = "Yes";
        } else if (value === false || value === "False" || value === "false") {
            el.textContent = "No";
        } else {
            el.textContent = value;
        }
    });
}

async function sendUpdate(element) {
    const settingKey = element.dataset.setting;
    let newValue = element.value;

    if (newValue === "" || Number.isNaN(Number(newValue))) return;

    // Clamp to the input's min/max (change events don't enforce them)
    let num = Number(newValue);
    if (element.min !== "") num = Math.max(num, Number(element.min));
    if (element.max !== "") num = Math.min(num, Number(element.max));
    element.value = String(num);

    if (element.dataset.lastValue === element.value) return;
    element.dataset.lastValue = element.value;

    // Volts shown in the UI -> millivolts sent to the hardware
    const scale = Number(element.dataset.scale) || 1;
    const outValue = String(Math.round(num * scale));

    // Write to the main key and any mirrored keys
    const keys = [settingKey];
    if (element.dataset.mirror) keys.push(element.dataset.mirror);

    console.log("Updating:", settingKey, "=", outValue);
    const response = await window.backendAPI.updateValue(settingKey, outValue);
    if (response && response.ERROR) {
        showError(response.ERROR);
        return;
    }
    console.log("Update response:", response);
}


//#region Debounce Functionality

/**
 * Returns debounced version of fn that only fires after the user has stopped
 *  calling if for 'delay' ms. used to prevent rapid input events (holding arrow key)
 * @param {Function} fn - The function to debounce
 * @param {number} delay - ms delay before fn is invoked
 */
function debounce(fn, delay) {
  let timer = null;
  return function(...args) {
    clearTimeout(timer);
    timer = setTimeout(() => fn.apply(this, args), delay);
  };
}


//#endregion


//#region Change Listeners

/**
 * Attaches a debounces change listener to every data-setting field
 */
function attachUpdateListeners() {
  const fields = document.querySelectorAll("[data-setting]");

  fields.forEach(el => {
    //Each element gets its own debounced instance so timers don't shar state
    const debouncedUpdate = debounce(sendUpdate, 300); // 300ms after last change
    el.addEventListener("change", () => {
      debouncedUpdate(el);
    })
  });
}

//#endregion


//#region Backend & Page Population & initialization

/**
 * Fetches current state from backend and populates the page.
 * Displays an error modal if the backend is unavailable or
 * returns error
 */
async function refreshBackendStatus() {
  if (!window.backendAPI) {
    console.error("Backend API not available!");
    return;
  }

  await restoreCachedConfiguration();
  const data = await window.backendAPI.populateAll("GetInitialValuesVolt");
  if (!data){
    showError();
    return;
  } 

  if (data.ERROR) {
    showError(data.ERROR);
    return;
  }

  populateSettings(data.VoltagePageValues);
  await restoreCachedConfiguration();
  updateTelemetry(data.VoltagePageValues);
}

document.addEventListener("DOMContentLoaded", () => {
  refreshBackendStatus(); //Fetch page state
  attachUpdateListeners();//set up change handlers for form fields
});

//#endregion

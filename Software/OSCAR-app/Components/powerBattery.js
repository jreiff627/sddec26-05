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

/**
 * Populates all [data-setting] form fields with values from backend. Selects
 *  are matched by display text.
 * @param {Object} data - Key/value map of setting names to current values
 */
function populateSettings(data) {
    if (!data) return;
    document.querySelectorAll("[data-setting]").forEach(el => {
        const key = el.dataset.setting;
        if (data[key] !== undefined) {
            if (el.tagName === "SELECT") {
                setDropdownByText(el, String(data[key]));
            } else {
                el.value = String(data[key]);
            }
        }
    });
}

/**
 * updates all data-telemetry display elements with live values from backend
 * Boolean (T/F) are rendered as Yes/No
 * @param {Object} data - Key/value map of telemetry names to their current values
 */
function updateTelemetry(data) {
    if (!data) return;
    document.querySelectorAll("[data-telemetry]").forEach(el => {
        const key = el.dataset.telemetry;
        if (data[key] !== undefined) {
            const value = data[key];
            if (value === true || value === "True" || value === "true") {
                el.textContent = "Yes";
            } else if (value === false || value === "False" || value === "false") {
                el.textContent = "No";
            } else {
                el.textContent = value;
            }
        }
    });
}

//#endregion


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

/**
 * Sends an updated field value to tbackend. Skips call if the value has
 *  not changed since last send
 * @param {HTMLElement} element - The changed data-setting element
 */
async function sendUpdate(element) {
  const settingKey = element.dataset.setting;
  const newValue = element.value;

  //Skip if the value is unchanged
  if (element.dataset.lastValue === newValue) return;
  element.dataset.lastValue = newValue;

  // debounce handles the throttling
  console.log("Updating:", settingKey, "=", newValue);
  const response = await window.backendAPI.updateValue(settingKey, newValue);

  if (response && response.ERROR) {
    showError(response.ERROR);
    return;
  }
  
  console.log("Update response:", response);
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
  await cacheFrontendConfiguration();
  updateTelemetry(data.VoltagePageValues);
}

document.addEventListener("DOMContentLoaded", () => {
  refreshBackendStatus(); //Fetch page state
  attachUpdateListeners();//set up change handlers for form fields
});

//#endregion


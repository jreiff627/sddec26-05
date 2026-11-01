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
        // data-setting is the set command / cache key; data-read is the key in the JSON response
        const readKey = el.dataset.read || el.dataset.setting;
        if (data[readKey] === undefined) return;
        if (el.dataset.group && (el.type === "text" || el.type === "number") &&
            !isConfigurationSettingCached(el)) return;

        if (el.tagName === "SELECT") {
            setDropdownByText(el, String(data[readKey]));
        } else {
            // Backend sends millivolts; the UI shows volts
            const scale = Number(el.dataset.scale) || 1;
            el.value = String(Number(data[readKey]) / scale);
        }
    });
}

/**
 * Seeds the configuration cache from hardware values for any grouped
 * setting that has no cached value yet. Cached values are never overwritten.
 */
async function seedUncachedSettings(data) {
  const update = {};
  const labels = {};

  document.querySelectorAll("[data-setting][data-group]").forEach(el => {
    if (isConfigurationSettingCached(el)) return;   // user/loaded value wins

    const readKey = el.dataset.read || el.dataset.setting;
    if (data[readKey] === undefined) return;

    // Put the hardware value in the field (millivolts -> volts etc.)
    if (el.tagName === "SELECT") {
      setDropdownByText(el, String(data[readKey]));
    } else {
      const scale = Number(el.dataset.scale) || 1;
      el.value = String(Number(data[readKey]) / scale);
    }

    // Cache what the field now shows, the same way configurationState.js does
    const { setting, group } = el.dataset;
    if (!update[group]) update[group] = {};
    update[group][setting] = getConfigurationSettingValue(el);

    const label = getConfigurationSettingDisplayLabel(el);
    if (label !== undefined) {
      if (!labels[group]) labels[group] = {};
      labels[group][setting] = label;
    }
  });

  if (Object.keys(update).length > 0) {
    await window.backendAPI.cacheConfiguration(update, labels);
  }
}

function isTrue(v) {
    return v === true || v === "True" || v === "true";
}

const PACK_BATTERY_COUNT = 4;

/**
 * Combines the four per-battery readings into pack-level values.
 *  - connected: how many batteries report connected
 *  - avgVoltage: mean voltage of the connected batteries
 *  - mAhUsed: sum across all batteries
 *  - currentDraw: sum across all batteries
 */
function computePackTelemetry(data) {
    let connected = 0;
    let voltSum = 0;
    let voltCount = 0;
    let mAhSum = 0;
    let drawSum = 0;

    for (let i = 1; i <= PACK_BATTERY_COUNT; i++) {
        const isConnected = isTrue(data[`Connected${i}`]);
        const volt = Number(data[`BatteryVolt${i}`]) || 0;

        if (isConnected) {
            connected++;
            voltSum += volt;
            voltCount++;
        }
        mAhSum += Number(data[`mAhUsed${i}`]) || 0;
        drawSum += Number(data[`CurrentDraw${i}`]) || 0;
    }

    return {
        PackConnected: `${connected} / ${PACK_BATTERY_COUNT}`,
        PackAvgVoltage: voltCount > 0 ? (voltSum / voltCount).toFixed(2) : "0.00",
        PackmAhUsed: String(Math.round(mAhSum)),
        PackCurrentDraw: String(Math.round(drawSum))
    };
}

function updateTelemetry(data) {
    if (!data) return;
    const pack = computePackTelemetry(data);

    document.querySelectorAll("[data-telemetry]").forEach(el => {
        const key = el.dataset.telemetry;
        if (pack[key] !== undefined) {
            el.textContent = pack[key];
        }
    });
}

async function sendUpdate(element) {
    const settingKey = element.dataset.setting;
    let outValue;

    if (element.tagName === "SELECT") {
        // Dropdowns send the selected option's text (matches how populateSettings reads it)
        const selected = element.options[element.selectedIndex];
        outValue = selected ? selected.text : "";
        if (outValue === "") return;
        if (element.dataset.lastValue === outValue) return;
        element.dataset.lastValue = outValue;
    } else {
        const newValue = element.value;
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
        outValue = String(Math.round(num * scale));
    }

    // Write to the main key and any mirrored keys
    const keys = [settingKey];
    if (element.dataset.mirror) keys.push(element.dataset.mirror);

    for (const key of keys) {
        console.log("Updating:", key, "=", outValue);
        const response = await window.backendAPI.updateValue(key, outValue);
        if (response && response.ERROR) {
            showError(response.ERROR);
            return;
        }
        console.log("Update response:", response);
    }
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

  try {
    await restoreCachedConfiguration();
    let data = await window.backendAPI.populateAll("GetInitialValuesVolt");
    console.log("populateAll raw response:", data);

    // If the backend hands back raw JSON text, parse it ourselves
    if (typeof data === "string") {
      try {
        data = JSON.parse(data);
      } catch (e) {
        console.error("Response is not valid JSON (truncated?):", e, data);
        showError("Backend returned invalid JSON");
        return;
      }
    }

    if (!data) {
      showError();
      return;
    }
    if (data.ERROR) {
      showError(data.ERROR);
      return;
    }
    if (!data.VoltagePageValues) {
      console.error("No VoltagePageValues in response:", data);
      showError("Unexpected response from backend");
      return;
    }

    populateSettings(data.VoltagePageValues);
    await seedUncachedSettings(data.VoltagePageValues);  
    await restoreCachedConfiguration();
    updateTelemetry(data.VoltagePageValues);
  } catch (err) {
    console.error("refreshBackendStatus failed:", err);
  }
}

document.addEventListener("DOMContentLoaded", () => {
  refreshBackendStatus(); //Fetch page state
  attachUpdateListeners();//set up change handlers for form fields
});

//#endregion

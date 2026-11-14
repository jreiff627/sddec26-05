/**
 * configurationState.js - This script handles the cached configuration state throughout
 * the application's life cycle in order for the save feature to collect relevant data
 * settings from the application rather than requesting from the flight controller.
 * 
 * Any webpage that contains relevant Load and Save data must source this script in 
 * order to be cached.
 */

function getConfigurationSettingValue(element) {
    if (element.type === "checkbox") return element.checked ? "1" : "0";
    if (element.tagName === "SPAN") return element.textContent.trim();
    return element.value;
}

function getConfigurationSettingDisplayLabel(element) {
    if (element.tagName === "SELECT") {
        return element.selectedOptions[0]?.textContent.trim();
    }
    if (element.type === "checkbox") {
        return element.checked ? element.dataset.displayOn : element.dataset.displayOff;
    }
    return undefined;
}

function getSessionStorage() {
    try {
        return window.sessionStorage;
    } catch (error) {
        console.warn("Session-only setting state is unavailable:", error);
        return null;
    }
}

function hasCachedConfigurationValue(cached, element) {
    const group = element.dataset.group;
    const key = element.dataset.setting;
    return Boolean(
        group &&
        key &&
        cached?.[group] &&
        Object.prototype.hasOwnProperty.call(cached[group], key) &&
        cached[group][key] !== null &&
        cached[group][key] !== undefined &&
        cached[group][key] !== ""
    );
}

function isConfigurationSettingCached(element) {
    return hasCachedConfigurationValue(
        window.__oscarCachedConfiguration || {},
        element
    );
}

function getSessionOnlyKey(element) {
    return element.dataset.sessionKey || element.id;
}

async function restoreCachedConfiguration() {
    const cached = await window.backendAPI.getCachedConfiguration();
    window.__oscarCachedConfiguration = cached && typeof cached === "object" ? cached : {};

    document.querySelectorAll("[data-setting][data-group]").forEach(element => {
        const groupSettings = cached[element.dataset.group];
        const key = element.dataset.setting;
        const hasValue = groupSettings &&
            Object.prototype.hasOwnProperty.call(groupSettings, key) &&
            hasCachedConfigurationValue(cached, element);
        if (!hasValue) {
            if (element.tagName === "SELECT" || element.type === "text" || element.type === "number") {
                element.value = "";
            }
            return;
        }

        const value = groupSettings[key];
        if (element.type === "checkbox") {
            element.checked = value === true || value === 1 || value === "1" ||
                value === "true" || value === "True";
        } else if (element.tagName === "SELECT") {
            const option = [...element.options].find(candidate =>
                candidate.value === String(value) || candidate.textContent.trim() === String(value)
            );
            if (option) element.value = option.value;
        } else if (element.tagName === "SPAN") {
            element.textContent = String(value);
        } else {
            element.value = String(value);
        }
        element.dataset.lastValue = String(value);
    });

    document.querySelectorAll("select:not([data-setting][data-group])").forEach(element => {
        const storage = getSessionStorage();
        const value = storage?.getItem(`oscar.session.${getSessionOnlyKey(element)}`);
        if (value !== null) element.value = value;
    });

    return cached;
}

function cacheSessionOnlySetting(element) {
    if (element.tagName !== "SELECT" || element.dataset.group) return;
    const key = getSessionOnlyKey(element);
    const storage = getSessionStorage();
    if (storage) storage.setItem(`oscar.session.${key}`, element.value);
}

/**
 *  Takes a full snapshot of the current page’s settings. 
 *  It scans all annotated controls and groups their values as declared
 *  in the HTML, then sends that snapshot to the main process.
 *  It’s called after a settings page populates its controls
 */
function cacheFrontendConfiguration() {
    const settings = {};
    const displayLabels = {};

    document.querySelectorAll("[data-setting][data-group]").forEach(element => {
        const { setting: key, group } = element.dataset;
        if (!settings[group]) settings[group] = {};
        settings[group][key] = getConfigurationSettingValue(element);

        const displayLabel = getConfigurationSettingDisplayLabel(element);
        if (displayLabel !== undefined) {
            if (!displayLabels[group]) displayLabels[group] = {};
            displayLabels[group][key] = displayLabel;
        }
    });

    return window.backendAPI.cacheConfiguration(settings, displayLabels);
}

/**
 * Caches the new value for an annotated setting when it changes.
 */
function cacheChangedConfigurationSetting(element) {
    if (element.tagName === "SELECT" && !element.dataset.group) {
        cacheSessionOnlySetting(element);
        return;
    }
    if (!element.matches("[data-setting][data-group]")) return;

    const { setting: key, group } = element.dataset;
    const update = { [group]: { [key]: getConfigurationSettingValue(element) } };
    const displayLabel = getConfigurationSettingDisplayLabel(element);
    const displayLabels = displayLabel === undefined ? {} : { [group]: { [key]: displayLabel } };
    window.backendAPI.cacheConfiguration(update, displayLabels);
}

/**
 * Seeds the configuration cache from hardware values for any grouped setting
 * that has no cached value yet. Cached (user-typed or loaded) values are never
 * overwritten. Call it after populateSettings and before the final
 * restoreCachedConfiguration().
 * @param {Object} data - Key/value map from the backend response
 */
async function seedUncachedSettings(data) {
  if (!data) return;
  const update = {};
  const labels = {};

  document.querySelectorAll("[data-setting][data-group]").forEach(el => {
    if (isConfigurationSettingCached(el)) return;

    const readKey = el.dataset.read || el.dataset.setting;
    if (data[readKey] === undefined || data[readKey] === null || data[readKey] === "") return;

    if (el.tagName === "SELECT") {
      const option = [...el.options].find(o => o.text === String(data[readKey]));
      if (!option) return;
      el.value = option.value;
    } else if (el.type === "checkbox") {
      const v = data[readKey];
      el.checked = v === true || v === "True" || v === "true" || v === 1 || v === "1";
    } else if (el.tagName === "SPAN") {
      el.textContent = String(data[readKey]);
    } else {
      const scale = Number(el.dataset.scale) || 1;
      el.value = el.type === "number"
        ? String(Number(data[readKey]) / scale)
        : String(data[readKey]);
    }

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

document.addEventListener("input", event => cacheChangedConfigurationSetting(event.target));
document.addEventListener("change", event => cacheChangedConfigurationSetting(event.target));
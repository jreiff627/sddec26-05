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
    if (!element.matches("[data-setting][data-group]")) return;

    const { setting: key, group } = element.dataset;
    const update = { [group]: { [key]: getConfigurationSettingValue(element) } };
    const displayLabel = getConfigurationSettingDisplayLabel(element);
    const displayLabels = displayLabel === undefined ? {} : { [group]: { [key]: displayLabel } };
    window.backendAPI.cacheConfiguration(update, displayLabels);
}

document.addEventListener("input", event => cacheChangedConfigurationSetting(event.target));
document.addEventListener("change", event => cacheChangedConfigurationSetting(event.target));
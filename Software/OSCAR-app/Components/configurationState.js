/**
 * configurationState.js - This script handles the cached configuration state throughout
 * the application's life cycle in order for the save feature to collect relevant data
 * settings from the application rather than requesting from the flight controller.
 * 
 * Any webpage that contains relevant Load and Save data must source this script in 
 * order to be cached.
 */

/**
 * configurationSettingGroups stores the relevant configuration settings to the Load and Save page
 */
const configurationSettingGroups = {
    config: new Set(["SetPilotName", "SetDroneName"]),
    motors: new Set(["mixerType", "motorDirection", "escProtocol", "motorStop", "escSensor", "motorIdle"]),
    battery: new Set([
        "VoltMeterSource_M1", "CurrentMeterSource_M1", "MinCellVoltage_M1",
        "WarningCellVoltage_M1", "BatteryCapacity_M1",
        "VoltMeterSource_M2", "CurrentMeterSource_M2", "MinCellVoltage_M2",
        "WarningCellVoltage_M2", "BatteryCapacity_M2"
    ])
};

function getConfigurationSettingKey(element) {
    return element.dataset.setting || (element.id === "mixerType" ? "mixerType" : null);
}

function getConfigurationSettingValue(element) {
    if (element.type === "checkbox") return element.checked ? "1" : "0";
    if (element.tagName === "SPAN") return element.textContent.trim();
    return element.value;
}

/**
 *  Takes a full snapshot of the current page’s settings. 
 *  It scans all matching controls, groups their values into config, 
 *  motors, and battery, then sends that snapshot to the main process.
 *  It’s called after a settings page populates its controls
 */
function cacheFrontendConfiguration() {
    const settings = { config: {}, motors: {}, battery: {} };

    document.querySelectorAll("[data-setting], #mixerType").forEach(element => {
        const key = getConfigurationSettingKey(element);
        for (const [group, keys] of Object.entries(configurationSettingGroups)) {
            if (keys.has(key)) {
                settings[group][key] = getConfigurationSettingValue(element);
                break;
            }
        }
    });

    return window.backendAPI.cacheConfiguration(settings);
}

/**
 * Takes a full snapshot of the current page’s settings. It scans all matching 
 * controls, groups their values into config, motors, and battery, then sends 
 * that snapshot to the main process. It’s called after a settings page 
 * populates its controls.
 */
function cacheChangedConfigurationSetting(element) {
    const key = getConfigurationSettingKey(element);
    for (const [group, keys] of Object.entries(configurationSettingGroups)) {
        if (!keys.has(key)) continue;
        const update = { config: {}, motors: {}, battery: {} };
        update[group][key] = getConfigurationSettingValue(element);
        window.backendAPI.cacheConfiguration(update);
        return;
    }
}

document.addEventListener("input", event => cacheChangedConfigurationSetting(event.target));
document.addEventListener("change", event => cacheChangedConfigurationSetting(event.target));
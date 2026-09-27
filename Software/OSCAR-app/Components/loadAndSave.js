/** 
 * loadAndSave.js - Saves current configuration to a file on the user's computer, 
 * and uploads the settings from previously saved files to the flight controller.
 */

/**
 * Parses current cached settings and saves them as a .json file to the user's computer
 */
async function collectCurrentConfiguration() {
    const settings = await window.backendAPI.getCachedConfiguration();
    const requiredSettings = {
        config: ["SetPilotName", "SetDroneName"],
        motors: ["mixerType", "motorDirection", "escProtocol", "motorStop", "escSensor", "motorIdle"],
        battery: [
            "VoltMeterSource_M1", "CurrentMeterSource_M1", "MinCellVoltage_M1",
            "WarningCellVoltage_M1", "BatteryCapacity_M1",
            "VoltMeterSource_M2", "CurrentMeterSource_M2", "MinCellVoltage_M2",
            "WarningCellVoltage_M2", "BatteryCapacity_M2"
        ]
    };

    const pageNames = {
        config: "Home",
        motors: "Motors",
        battery: "Power & Battery"
    };

    // If one of the required pages has not been cached, the user will be prompted to 
    // select the settings from the required page(s) detected as missing.
    const pagesToLoad = Object.entries(requiredSettings)
        .filter(([group, keys]) => !settings[group] || keys.some(key => settings[group][key] === undefined))
        .map(([group]) => pageNames[group]);

    if (pagesToLoad.length > 0) {
        throw new Error(`Open these pages to load their settings before saving: ${pagesToLoad.join(", ")}.`);
    }

    return {
        formatVersion: 1,
        savedAt: new Date().toISOString(),
        settings
    };
}

/**
 * Save Configuration Click listener - invokes the backend saveConfiguration function
 * with the current configuration collected from the cache
 */
document.getElementById("saveConfiguration").addEventListener("click", async () => {
    try {
        const configuration = await collectCurrentConfiguration();
        const result = await window.backendAPI.saveConfiguration(configuration);
        if (result.canceled) return;
        // Update the page's status/name here if desired.
    } catch (error) {
        showError(error.message);
    }
});
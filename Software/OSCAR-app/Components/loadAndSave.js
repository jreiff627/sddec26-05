/** 
 * loadAndSave.js - Saves current configuration to a file on the user's computer, 
 * and uploads the settings from previously saved files to the flight controller.
 */

/**
 * Parses current cached settings and saves them as a .json file to the user's computer
 */
async function collectCurrentConfiguration() {
    const settings = await window.backendAPI.getCachedConfiguration();
    const missingPages = new Set();

    document.querySelectorAll("[data-setting][data-group][data-source-page]").forEach(element => {
        const { setting: key, group, sourcePage } = element.dataset;
        if (!settings[group] || settings[group][key] === undefined) {
            missingPages.add(sourcePage);
        }
    });

    if (missingPages.size > 0) {
        throw new Error(`Open these pages to load their settings before saving: ${[...missingPages].join(", ")}.`);
    }

    const { displayLabels, ...configurationSettings } = settings;
    return {
        formatVersion: 1,
        savedAt: new Date().toISOString(),
        settings: configurationSettings
    };
}

/**
 * Displays the cached settings represented by the preview cards.
 */
async function refreshConfigurationPreview() {
    const settings = await window.backendAPI.getCachedConfiguration();
    if (!settings || typeof settings !== "object") {
        throw new Error("Could not load the cached configuration.");
    }

    document.querySelectorAll("[data-setting][data-group][data-source-page]").forEach(element => {
        const { setting: key, group } = element.dataset;
        const groupSettings = settings[group];
        const hasValue = groupSettings &&
            Object.prototype.hasOwnProperty.call(groupSettings, key) &&
            groupSettings[key] !== undefined &&
            groupSettings[key] !== null &&
            groupSettings[key] !== "";

        if (!hasValue) {
            element.textContent = "Unset";
            element.classList.add("is-unset");
            return;
        }

        const value = String(groupSettings[key]);
        element.textContent = settings.displayLabels?.[group]?.[key] || value;
        element.classList.remove("is-unset");
    });
}

document.querySelectorAll("[data-setting][data-group][data-source-page]").forEach(element => {
    if (element.textContent.trim() === "Unset") {
        element.classList.add("is-unset");
    }
});

document.addEventListener("DOMContentLoaded", async () => {
    try {
        await refreshConfigurationPreview();
    } catch (error) {
        showError(error.message);
    }
});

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
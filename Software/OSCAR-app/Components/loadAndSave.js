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
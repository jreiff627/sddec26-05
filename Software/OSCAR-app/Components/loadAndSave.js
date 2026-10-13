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

function isPlainObject(value) {
    return value !== null && typeof value === "object" && !Array.isArray(value);
}

function buildConfigurationImportRules(sourcePages) {
    if (!isPlainObject(sourcePages)) {
        throw new Error("Could not load the settings page definitions.");
    }

    const rules = Object.create(null);
    for (const [pageName, markup] of Object.entries(sourcePages)) {
        if (typeof markup !== "string") {
            throw new Error(`Could not read settings definitions from ${pageName}.`);
        }

        const page = new DOMParser().parseFromString(markup, "text/html");
        page.querySelectorAll("[data-setting][data-group]").forEach(element => {
            const { setting: key, group, cmd, cmdOn, cmdOff } = element.dataset;
            if (!/^[A-Za-z0-9_]+$/.test(group) || !/^[A-Za-z0-9_]+$/.test(key)) {
                throw new Error(`Invalid setting metadata in ${pageName}.`);
            }

            let rule;
            if (element.type === "checkbox") {
                rule = { type: "boolean" };
            } else if (element.tagName === "SELECT") {
                rule = {
                    type: "enum",
                    values: [...element.options].map(option => option.value),
                    labels: Object.fromEntries([...element.options].map(option => [
                        option.value,
                        option.textContent.trim()
                    ]))
                };
                if (rule.values.length === 0) {
                    throw new Error(`${group}.${key} has no selectable values in ${pageName}.`);
                }
            } else if (element.type === "number") {
                rule = { type: "number" };
                for (const attribute of ["min", "max", "step"]) {
                    const value = element.getAttribute(attribute);
                    if (value !== null && value !== "any") {
                        const number = Number(value);
                        if (!Number.isFinite(number)) {
                            throw new Error(`${group}.${key} has invalid ${attribute} metadata in ${pageName}.`);
                        }
                        rule[attribute] = number;
                    }
                }
            } else if (element.type === "text") {
                rule = { type: "text" };
            } else {
                rule = { type: "unsupported" };
            }

            if (cmdOn || cmdOff) {
                if (!cmdOn || !cmdOff || rule.type !== "boolean") {
                    throw new Error(`${group}.${key} has incomplete toggle command metadata in ${pageName}.`);
                }
                rule.commands = { on: cmdOn, off: cmdOff };
                rule.labels = {
                    "1": element.dataset.displayOn || "On",
                    "0": element.dataset.displayOff || "Off"
                };
            } else {
                rule.command = cmd || key;
            }

            if (element.hasAttribute("data-cache-only")) {
                rule.unsupported = "This setting is marked cache-only in its settings page.";
            } else if (element.dataset.configLoadable === "false") {
                rule.unsupported = "Its settings page marks this setting as unavailable for controller writes.";
            } else if (rule.type === "unsupported") {
                rule.unsupported = "This setting is not an editable control.";
            }

            if (!rules[group]) rules[group] = Object.create(null);
            if (Object.prototype.hasOwnProperty.call(rules[group], key)) {
                throw new Error(`Duplicate setting definition: ${group}.${key}.`);
            }
            rules[group][key] = rule;
        });
    }

    return rules;
}

function normalizeImportedValue(group, key, value, rule) {
    const settingName = `${group}.${key}`;

    if (rule.type === "text") {
        if (typeof value !== "string" || value.includes("\0") ||
            new TextEncoder().encode(value).length > 4088) {
            throw new Error(`${settingName} must be a string of at most 4088 UTF-8 bytes.`);
        }
        return value;
    }

    if (rule.type === "boolean") {
        if (value === true || value === 1 || value === "1" || value === "true") return "1";
        if (value === false || value === 0 || value === "0" || value === "false") return "0";
        throw new Error(`${settingName} must be true/false or 1/0.`);
    }

    if (rule.type === "enum") {
        const normalized = String(value);
        if (!rule.values.includes(normalized)) {
            throw new Error(`${settingName} has an unsupported value: ${JSON.stringify(value)}.`);
        }
        return normalized;
    }

    if (rule.type === "number") {
        if ((typeof value !== "string" && typeof value !== "number") ||
            String(value).trim() === "" || !Number.isFinite(Number(value))) {
            throw new Error(`${settingName} must be a finite number.`);
        }

        const number = Number(value);
        if ((rule.min !== undefined && number < rule.min) ||
            (rule.max !== undefined && number > rule.max)) {
            const bounds = rule.min !== undefined && rule.max !== undefined
                ? `between ${rule.min} and ${rule.max}`
                : rule.min !== undefined ? `at least ${rule.min}` : `at most ${rule.max}`;
            throw new Error(`${settingName} must be ${bounds}.`);
        }
        if (rule.step && rule.step !== 1 &&
            Math.abs((number - (rule.min || 0)) / rule.step -
                Math.round((number - (rule.min || 0)) / rule.step)) > 1e-8) {
            throw new Error(`${settingName} must use increments of ${rule.step}.`);
        }
        return String(number);
    }

    throw new Error(`${settingName} is not an editable setting.`);
}

function validateConfigurationFile(configuration, configurationImportRules) {
    if (!isPlainObject(configuration) || configuration.formatVersion !== 1 ||
        !isPlainObject(configuration.settings)) {
        throw new Error("This is not a supported OSCAR configuration file (expected formatVersion 1).");
    }

    const allowedRootKeys = new Set(["formatVersion", "savedAt", "settings"]);
    for (const key of Object.keys(configuration)) {
        if (!allowedRootKeys.has(key)) throw new Error(`Unexpected configuration field: ${key}.`);
    }

    const operations = [];
    const unsupported = [];
    for (const [group, values] of Object.entries(configuration.settings)) {
        const groupRules = configurationImportRules[group];
        if (!Object.prototype.hasOwnProperty.call(configurationImportRules, group) ||
            !groupRules || !isPlainObject(values)) {
            throw new Error(`Unsupported configuration group: ${group}.`);
        }

        for (const [key, value] of Object.entries(values)) {
            const rule = Object.prototype.hasOwnProperty.call(groupRules, key) ? groupRules[key] : null;
            if (!rule) throw new Error(`Unsupported setting: ${group}.${key}.`);

            if (rule.unsupported) {
                if (value === null || (typeof value !== "string" &&
                    typeof value !== "number" && typeof value !== "boolean")) {
                    throw new Error(`${group}.${key} must contain a simple JSON value.`);
                }
                unsupported.push({ name: `${group}.${key}`, reason: rule.unsupported });
                continue;
            }
            const normalizedValue = normalizeImportedValue(group, key, value, rule);

            const operation = {
                group,
                key,
                name: `${group}.${key}`,
                value: normalizedValue
            };

            if (rule.command) {
                operation.command = rule.command;
                operation.payload = normalizedValue;
            } else {
                operation.command = normalizedValue === "1" ? rule.commands.on : rule.commands.off;
                operation.payload = normalizedValue;
            }
            operations.push(operation);
        }
    }

    if (operations.length === 0) {
        throw new Error(unsupported.length
            ? "This file contains no settings that the connected controller can currently apply."
            : "This configuration file does not contain any settings to apply.");
    }

    return { operations, unsupported };
}

function formatSettingName(key) {
    return key
        .replace(/([a-z0-9])([A-Z])/g, "$1 $2")
        .replace(/_/g, " ")
        .replace(/\b\w/g, character => character.toUpperCase());
}

function showConfigurationReview(fileName, operations, unsupported, rules) {
    const dialog = document.getElementById("configurationReviewDialog");
    const title = document.getElementById("configurationReviewTitle");
    const summary = document.getElementById("configurationReviewSummary");
    const supportedList = document.getElementById("configurationReviewSettings");
    const skippedSection = document.getElementById("configurationReviewSkippedSection");
    const skippedList = document.getElementById("configurationReviewSkipped");
    const applyButton = document.getElementById("applyConfiguration");
    const cancelButtons = [
        document.getElementById("cancelConfiguration"),
        document.getElementById("cancelConfigurationFooter")
    ];
    const groupNames = { config: "Personalization", motors: "Motor settings", battery: "Battery settings" };

    title.textContent = `Review ${fileName}`;
    summary.textContent = `${operations.length} supported setting${operations.length === 1 ? "" : "s"} will be sent to the flight controller.`;
    supportedList.replaceChildren();

    const groupedOperations = new Map();
    for (const operation of operations) {
        if (!groupedOperations.has(operation.group)) groupedOperations.set(operation.group, []);
        groupedOperations.get(operation.group).push(operation);
    }

    for (const [group, groupOperations] of groupedOperations) {
        const section = document.createElement("section");
        section.className = "configuration-review-group";
        const heading = document.createElement("h3");
        heading.textContent = groupNames[group] || formatSettingName(group);
        const list = document.createElement("dl");
        list.className = "configuration-review-list";

        for (const operation of groupOperations) {
            const rule = rules[group][operation.key];
            const label = document.createElement("dt");
            const value = document.createElement("dd");
            label.textContent = formatSettingName(operation.key);
            value.textContent = rule.labels?.[operation.value] || operation.value;
            list.append(label, value);
        }

        section.append(heading, list);
        supportedList.append(section);
    }

    skippedList.replaceChildren();
    skippedSection.hidden = unsupported.length === 0;
    for (const setting of unsupported) {
        const item = document.createElement("li");
        const name = document.createElement("strong");
        const reason = document.createElement("span");
        name.textContent = formatSettingName(setting.name.split(".").at(-1));
        reason.textContent = setting.reason;
        item.append(name, reason);
        skippedList.append(item);
    }

    applyButton.textContent = `Apply ${operations.length} setting${operations.length === 1 ? "" : "s"}`;

    return new Promise(resolve => {
        const handleApply = () => dialog.close("apply");
        const handleCancel = () => dialog.close("cancel");
        const finish = accepted => {
            applyButton.removeEventListener("click", handleApply);
            cancelButtons.forEach(button => button.removeEventListener("click", handleCancel));
            dialog.removeEventListener("close", handleClose);
            resolve(accepted);
        };
        const handleClose = () => finish(dialog.returnValue === "apply");
        applyButton.addEventListener("click", handleApply);
        cancelButtons.forEach(button => button.addEventListener("click", handleCancel));
        dialog.addEventListener("close", handleClose, { once: true });
        dialog.showModal();
    });
}

function parseControllerResponse(raw, action) {
    let response = raw;
    if (typeof response === "string") {
        try {
            response = JSON.parse(response);
        } catch {
            throw new Error(`${action} returned an unreadable controller response.`);
        }
    }

    if (!isPlainObject(response)) {
        throw new Error(`${action} did not return a valid controller response.`);
    }
    if (response.ERROR) throw new Error(`${action} failed: ${response.ERROR}`);
    return response;
}

function setConfigurationStatus(message) {
    const status = document.getElementById("configurationStatus");
    if (status) status.textContent = message;
}

function showSaveReviewConfirmation() {
    const dialog = document.getElementById("saveReviewDialog");
    const confirmButton = document.getElementById("confirmSaveConfiguration");
    const cancelButtons = [
        document.getElementById("cancelSaveConfiguration"),
        document.getElementById("cancelSaveConfigurationFooter")
    ];

    return new Promise(resolve => {
        const finish = confirmed => {
            confirmButton.removeEventListener("click", handleConfirm);
            cancelButtons.forEach(button => button.removeEventListener("click", handleCancel));
            dialog.removeEventListener("close", handleClose);
            resolve(confirmed);
        };
        const handleConfirm = () => dialog.close("confirm");
        const handleCancel = () => dialog.close("cancel");
        const handleClose = () => finish(dialog.returnValue === "confirm");

        confirmButton.addEventListener("click", handleConfirm);
        cancelButtons.forEach(button => button.addEventListener("click", handleCancel));
        dialog.addEventListener("close", handleClose, { once: true });
        dialog.showModal();
    });
}

async function importConfigurationFile(file) {
    if (!file || !file.name.toLowerCase().endsWith(".json")) {
        throw new Error("Choose an OSCAR .json configuration file.");
    }
    if (file.size > 1024 * 1024) {
        throw new Error("Configuration files must be 1 MB or smaller.");
    }

    let configuration;
    try {
        configuration = JSON.parse(await file.text());
    } catch (error) {
        if (error instanceof SyntaxError) throw new Error("The selected file does not contain valid JSON.");
        throw error;
    }

    const sourcePages = await window.backendAPI.getConfigurationSourceHtml();
    const configurationImportRules = buildConfigurationImportRules(sourcePages);
    const { operations, unsupported } = validateConfigurationFile(configuration, configurationImportRules);
    const accepted = await showConfigurationReview(file.name, operations, unsupported, configurationImportRules);
    if (!accepted) {
        setConfigurationStatus("Load canceled");
        return;
    }

    setConfigurationStatus("Checking flight controller...");
    parseControllerResponse(await window.backendAPI.populateAll("GetHomePageData"), "Controller connection check");

    const applied = [];
    let failure = null;
    setConfigurationStatus(`Applying 0 of ${operations.length} settings...`);

    for (const operation of operations) {
        try {
            parseControllerResponse(
                await window.backendAPI.updateValue(operation.command, operation.payload),
                `Applying ${operation.name}`
            );
            applied.push(operation);
            setConfigurationStatus(`Applying ${applied.length} of ${operations.length} settings...`);
        } catch (error) {
            failure = { operation, error };
            break;
        }
    }

    if (applied.length) {
        const updates = {};
        const displayLabels = {};
        for (const operation of applied) {
            if (!updates[operation.group]) updates[operation.group] = {};
            updates[operation.group][operation.key] = operation.value;

            if (operation.key === "motorDirection" || operation.key === "motorStop" ||
                operation.key === "escSensor") {
                if (!displayLabels[operation.group]) displayLabels[operation.group] = {};
                const labels = operation.key === "motorDirection"
                    ? ["Default", "Reversed"]
                    : ["Disabled", "Enabled"];
                displayLabels[operation.group][operation.key] = labels[operation.value === "1" ? 1 : 0];
            }
        }

        try {
            const cached = await window.backendAPI.cacheConfiguration(updates, displayLabels);
            if (!cached) throw new Error("The local configuration cache rejected the update.");
            await refreshConfigurationPreview();
        } catch (error) {
            setConfigurationStatus("Applied to controller; local preview update failed");
            throw new Error(`Settings were applied, but the local configuration preview could not be updated: ${error.message}`);
        }
    }

    if (failure) {
        const message = `Applied ${applied.length} of ${operations.length} settings. ` +
            `${failure.operation.name} failed: ${failure.error.message}`;
        setConfigurationStatus(`Partially applied (${applied.length}/${operations.length})`);
        throw new Error(message);
    }

    const skipped = unsupported.length ? `; skipped ${unsupported.length} unsupported setting(s)` : "";
    setConfigurationStatus(`Applied ${applied.length} setting(s)${skipped}`);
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
        if (!await showSaveReviewConfirmation()) return;

        const result = await window.backendAPI.saveConfiguration(configuration);
        if (result.canceled) return;
        // Update the page's status/name here if desired.
    } catch (error) {
        showError(error.message);
    }
});

const configurationFileInput = document.getElementById("configurationFile");
document.getElementById("loadConfiguration").addEventListener("click", () => {
    configurationFileInput.value = "";
    configurationFileInput.click();
});

configurationFileInput.addEventListener("change", async () => {
    const file = configurationFileInput.files[0];
    if (!file) return;

    document.getElementById("configurationFileName").textContent = file.name;
    try {
        await importConfigurationFile(file);
    } catch (error) {
        const status = document.getElementById("configurationStatus");
        if (!status || (!status.textContent.startsWith("Partially applied") &&
            !status.textContent.startsWith("Applied to controller"))) {
            setConfigurationStatus("Load failed");
        }
        showError(error.message);
    }
});
const configurationImport = (() => {
    function isPlainObject(value) {
        return value !== null && typeof value === "object" && !Array.isArray(value);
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
            if (!isPlainObject(values)) {
                throw new Error(`Unsupported configuration group: ${group}.`);
            }
            if (!Object.prototype.hasOwnProperty.call(configurationImportRules, group) ||
                !groupRules) {
                for (const key of Object.keys(values)) {
                    unsupported.push({
                        name: `${group}.${key}`,
                        reason: "This setting group is no longer supported by the current application."
                    });
                }
                continue;
            }

            for (const [key, value] of Object.entries(values)) {
                const rule = Object.prototype.hasOwnProperty.call(groupRules, key) ? groupRules[key] : null;
                if (!rule) {
                    unsupported.push({
                        name: `${group}.${key}`,
                        reason: "This setting is no longer supported by the current application."
                    });
                    continue;
                }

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

    return { isPlainObject, normalizeImportedValue, validateConfigurationFile };
})();

if (typeof module !== "undefined" && module.exports) {
    module.exports = configurationImport;
}
if (typeof window !== "undefined") {
    window.OSCARConfigurationImport = configurationImport;
}

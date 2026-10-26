const { describe, it } = require("node:test");
const assert = require("node:assert/strict");
const { validateConfigurationFile } = require("../Components/configurationImport");

const importRules = {
    motors: {
        Throttle: {
            type: "number",
            command: "SetThrottle",
            min: 0,
            max: 100
        }
    }
};

describe("validateConfigurationFile", () => {
    it("normalizes a valid number into a controller operation", () => {
        const configuration = {
            formatVersion: 1,
            settings: {
                motors: {
                    Throttle: 50
                }
            }
        };

        assert.deepEqual(validateConfigurationFile(configuration, importRules), {
            operations: [{
                group: "motors",
                key: "Throttle",
                name: "motors.Throttle",
                value: "50",
                command: "SetThrottle",
                payload: "50"
            }],
            unsupported: []
        });
    });

    it("rejects a number outside its configured range", () => {
        const configuration = {
            formatVersion: 1,
            settings: {
                motors: {
                    Throttle: 101
                }
            }
        };

        assert.throws(
            () => validateConfigurationFile(configuration, importRules),
            { message: "motors.Throttle must be between 0 and 100." }
        );
    });
});

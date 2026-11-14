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

    it("skips settings no longer supported while retaining current settings", () => {
        const configuration = {
            formatVersion: 1,
            settings: {
                motors: {
                    Throttle: 50,
                    mixerType: "QUAD X",
                    motorStop: "1",
                    escSensor: "1"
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
            unsupported: [
                {
                    name: "motors.mixerType",
                    reason: "This setting is no longer supported by the current application."
                },
                {
                    name: "motors.motorStop",
                    reason: "This setting is no longer supported by the current application."
                },
                {
                    name: "motors.escSensor",
                    reason: "This setting is no longer supported by the current application."
                }
            ]
        });
    });
});

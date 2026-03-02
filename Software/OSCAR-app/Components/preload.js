// Components/preload.js
const { contextBridge } = require("electron");
const path = require("path");

// Require your native addon **relative to preload.js**
const addon = require(path.join(__dirname, "../build/Release/serial_addon.node"));

// Expose a safe API to the renderer
contextBridge.exposeInMainWorld("backendAPI", {
  populateAll: (command) => {
    try {
      const jsonString = addon.populateAll(command);
      return JSON.parse(jsonString); // Always return JS object
    } catch (err) {
      console.error("Error calling backend:", err);
      return null;
    }
  },
  updateValue: (command, payload) => {
    try{
    const jsonString = addon.updateValue(command, payload);
    console.log("Raw string from addon: ", jsonString);
    return JSON.parse(jsonString);
    }catch(e){
      console.error("Error calling updateValue: ", err);
      return null;
    }

  }
});

const jsonString = addon.populateAll(command);
console.log("Raw string from addon:", jsonString);  // add this
return JSON.parse(jsonString);
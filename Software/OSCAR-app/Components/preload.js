const { contextBridge, ipcRenderer } = require('electron');

// contextBridge.exposeInMainWorld('api', {
//   checkSerial: () => ipcRenderer.invoke('get-backend-status')
// });


// const addon = require('./build/Release/addon.node');

// // Start streaming
// addon.startReading("COM4", (message) => {
//   console.log("RAW:", message);

//   const header = message.slice(0, 2);
//   const json = message.slice(2).trim();

//   console.log("Header:", header);
//   console.log("JSON:", JSON.parse(json));
// });

// // Send command
// const header = [0x01, 0x02];
// const ascii = new TextEncoder().encode("updateValue");
// const packet = new Uint8Array([...header, ...ascii, 0x0A]); // newline

// addon.writeArray("COM4", packet);
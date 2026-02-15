const { contextBridge, ipcRenderer } = require('electron');

contextBridge.exposeInMainWorld('api', {
  checkSerial: () => ipcRenderer.invoke('get-backend-status')
});

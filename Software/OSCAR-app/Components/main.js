const { app, BrowserWindow, ipcMain } = require('electron'); // Added ipcMain here
const path = require('path');

// 1. Load your newly built C backend
// Since main.js is in /Components, we go up one level to find /build
const serialBackend = require('../build/Release/serial_addon.node');

// 2. Define the single createWindow function
const createWindow = () => {
  const win = new BrowserWindow({
    width: 800,
    height: 600,
    webPreferences: {
      // Points to preload.js inside the same /Components folder
      preload: path.join(__dirname, 'preload.js'), 
    }
  });

  // Path to your HTML file relative to this /Components folder
  win.loadFile(path.join(__dirname, '../HTML/index.html'));
};

// // 3. Handle IPC requests from the UI to the C backend
// ipcMain.handle('get-backend-status', () => {
//   return serialBackend.getLibStatus(); // Calls your C function
// });

// 4. App Lifecycle
app.whenReady().then(() => {
  createWindow();

  app.on('activate', () => {
    if (BrowserWindow.getAllWindows().length === 0) {
      createWindow();
    }
  });
});

app.on('window-all-closed', () => {
  if (process.platform !== 'darwin') {
    app.quit();
  }
});

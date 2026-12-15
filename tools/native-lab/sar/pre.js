const { contextBridge, ipcRenderer } = require('electron');
contextBridge.exposeInMainWorld('sar', { status: () => ipcRenderer.invoke('al:sar-status'), arm: () => ipcRenderer.invoke('al:sar-arm') });

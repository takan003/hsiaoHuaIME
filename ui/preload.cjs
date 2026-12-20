const { contextBridge, ipcRenderer } = require('electron');

contextBridge.exposeInMainWorld('wanyung', {
  close() {
    ipcRenderer.send('close');
  },
  open(url) {
    ipcRenderer.send('open', url);
  },
  onPage(callback) {
    ipcRenderer.on('page', (_event, page) => callback(page));
  },
  fit(size) {
    ipcRenderer.send('fit', size);
  },
});

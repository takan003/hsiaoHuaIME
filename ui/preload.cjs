const { contextBridge, ipcRenderer } = require('electron');

contextBridge.exposeInMainWorld('hsiaoHua', {
  close() {
    ipcRenderer.send('close');
  },
  open(url) {
    ipcRenderer.send('open', url);
  },
  checkLatest() {
    return ipcRenderer.invoke('version:check');
  },
  onPage(callback) {
    ipcRenderer.on('page', (_event, page) => callback(page));
  },
  fit(size) {
    ipcRenderer.send('fit', size);
  },
  loadSettings() {
    return ipcRenderer.invoke('settings:load');
  },
  listFonts() {
    return ipcRenderer.invoke('fonts:list');
  },
  saveSettings(settings) {
    return ipcRenderer.invoke('settings:save', settings);
  },
  loadPhrases() {
    return ipcRenderer.invoke('phrases:load');
  },
  savePhrases(phrases) {
    return ipcRenderer.invoke('phrases:save', phrases);
  },
  guessReading(text) {
    return ipcRenderer.invoke('phrases:guess', text);
  },
  exportPhrases() {
    return ipcRenderer.invoke('phrases:export');
  },
  importPhrases() {
    return ipcRenderer.invoke('phrases:import');
  },
  freqStatus() {
    return ipcRenderer.invoke('freq:status');
  },
  exportFreq() {
    return ipcRenderer.invoke('freq:export');
  },
  importFreq() {
    return ipcRenderer.invoke('freq:import');
  },
  exportSymbolHotkeys(symbolHotkeys) {
    return ipcRenderer.invoke('symbol-hotkeys:export', symbolHotkeys);
  },
  importSymbolHotkeys() {
    return ipcRenderer.invoke('symbol-hotkeys:import');
  },
});

const { app, BrowserWindow, dialog, ipcMain, shell } = require('electron');
const fs = require('fs');
const path = require('path');
const freq = require('./freq.cjs');
const reading = require('./reading.cjs');

function dataDir() {
  const base = process.env.LOCALAPPDATA || app.getPath('appData');
  const dir = path.join(base, 'HsiaoHuaIME');
  const legacy = path.join(base, 'wanYung');
  fs.mkdirSync(dir, { recursive: true });
  for (const name of ['settings.json', 'custom-phrases.json', 'habits.json', 'user-freq.json']) {
    const dest = path.join(dir, name);
    const src = path.join(legacy, name);
    if (!fs.existsSync(dest) && fs.existsSync(src)) fs.copyFileSync(src, dest);
  }
  return dir;
}

function readJson(name, fallback) {
  try {
    return JSON.parse(fs.readFileSync(path.join(dataDir(), name), 'utf8'));
  } catch {
    return fallback;
  }
}

function writeJson(name, value) {
  fs.writeFileSync(path.join(dataDir(), name), JSON.stringify(value, null, 2));
}

function phraseOccPath() {
  const staged = path.join(__dirname, 'phrase.occ');
  if (fs.existsSync(staged)) return staged;
  return path.join(__dirname, '..', 'data', 'vendor', 'mcbopomofo', 'phrase.occ');
}

function loadUserFreq() {
  const stored = readJson('user-freq.json', null);
  if (!stored) {
    const created = { source: 'McBopomofo phrase.occ', added: {} };
    writeJson('user-freq.json', created);
    return created;
  }
  return {
    source: 'McBopomofo phrase.occ',
    added: freq.normalizeAdded(stored.added),
  };
}

function saveUserFreq(added) {
  writeJson('user-freq.json', {
    source: 'McBopomofo phrase.occ',
    added: freq.normalizeAdded(added),
  });
}

const allowed = new Set([
  'https://github.com/takan003/hsiaoHuaIME',
  'https://p.ecpay.com.tw/36FF207',
]);

function pageFromArgv(argv) {
  const hit = argv.find((item) => item.startsWith('--page='));
  const page = hit ? hit.slice('--page='.length) : 'about';
  return page === 'settings' ? 'settings' : 'about';
}

let win = null;

function showPage(page) {
  if (win && !win.isDestroyed()) {
    if (win.isMinimized()) win.restore();
    win.show();
    win.focus();
    win.webContents.send('page', page);
    return;
  }

  win = new BrowserWindow({
    width: 320,
    height: 240,
    resizable: false,
    useContentSize: true,
    maximizable: false,
    fullscreenable: false,
    frame: false,
    center: true,
    show: false,
    title: '小花輸入法',
    icon: path.join(__dirname, 'logo-flower.ico'),
    backgroundColor: '#f4efe4',
    autoHideMenuBar: true,
    webPreferences: {
      preload: path.join(__dirname, 'preload.cjs'),
      contextIsolation: true,
      nodeIntegration: false,
      sandbox: true,
    },
  });

  win.loadFile(path.join(__dirname, 'index.html'), { query: { page } });
  win.once('ready-to-show', () => {
    win.show();
    win.focus();
  });
  win.on('closed', () => {
    win = null;
  });
}

const locked = app.requestSingleInstanceLock();
if (!locked) {
  app.quit();
} else {
  app.on('second-instance', (_event, argv) => {
    showPage(pageFromArgv(argv));
  });

  app.setName('小花輸入法');
  app.setAppUserModelId('HsiaoHua.IME');
  app.whenReady().then(() => {
    showPage(pageFromArgv(process.argv));
  });
}

ipcMain.on('close', () => {
  if (win && !win.isDestroyed()) win.close();
});

ipcMain.on('fit', (_event, size) => {
  if (!win || win.isDestroyed() || !size) return;
  const width = Math.max(280, Math.ceil(Number(size.width) || 0));
  const height = Math.max(160, Math.ceil(Number(size.height) || 0));
  win.setContentSize(width, height);
  win.center();
});

ipcMain.on('open', (_event, url) => {
  if (allowed.has(url)) shell.openExternal(url);
});

ipcMain.handle('settings:load', () => readJson('settings.json', {
  layout: 'daqian',
  emoji: true,
  rareChars: true,
  candidateHabit: false,
  association: 'forward',
  associationHabit: false,
  customHabit: false,
  phraseCandidates: true,
  mcbWeight: 40,
  mineWeight: 60,
  symbolTable: 'win10',
}));

ipcMain.handle('settings:save', (_event, settings) => {
  writeJson('settings.json', settings);
  return true;
});

ipcMain.handle('phrases:load', () => readJson('custom-phrases.json', []));

ipcMain.handle('phrases:save', (_event, phrases) => {
  writeJson('custom-phrases.json', phrases);
  return true;
});

ipcMain.handle('phrases:guess', (_event, text) => reading.guessReading(text));

ipcMain.handle('phrases:export', async () => {
  const phrases = readJson('custom-phrases.json', []);
  const picked = await dialog.showSaveDialog(win, {
    title: '匯出自訂常用詞語庫',
    defaultPath: '小花輸入法-自訂常用詞語庫.txt',
    filters: [{ name: '詞語庫', extensions: ['txt'] }],
  });
  if (picked.canceled || !picked.filePath) return { ok: false, canceled: true };
  const lines = ['# 小花輸入法自訂常用詞語庫'];
  for (const phrase of Array.isArray(phrases) ? phrases : []) {
    const text = String(phrase?.text ?? '').trim();
    const readingText = String(phrase?.reading ?? '').trim();
    if (!text || !readingText) continue;
    lines.push(`${text} ${readingText}`);
  }
  fs.writeFileSync(picked.filePath, `${lines.join('\n')}\n`, 'utf8');
  return { ok: true, path: picked.filePath, count: Math.max(0, lines.length - 1) };
});

const IMPORT_RULES = [
  '1. 熱鍵：匯入的檔案會取代目前的熱鍵與符號組合。',
  '2. 詞頻：相同詞條保留數字較高的一方。',
  '3. 自訂常用字詞：相同的去掉，新的繼續累加。',
].join('\n');

async function confirmImport(title) {
  const confirm = await dialog.showMessageBox(win, {
    type: 'info',
    buttons: ['繼續匯入', '取消'],
    defaultId: 0,
    cancelId: 1,
    title,
    message: '匯入會採用整合方式',
    detail: IMPORT_RULES,
  });
  return confirm.response === 0;
}

function mergePhraseLibrary(current, imported) {
  const phrases = [];
  const seen = new Set();
  for (const phrase of [...(Array.isArray(current) ? current : []), ...imported]) {
    const text = String(phrase?.text ?? '').trim();
    const reading = String(phrase?.reading ?? '').trim().replace(/\s+/g, ' ');
    if (!text || !reading) continue;
    const key = `${text}\n${reading}`;
    if (seen.has(key)) continue;
    seen.add(key);
    phrases.push({ text, reading });
  }
  return phrases;
}

function parsePhraseLibrary(text) {
  const phrases = [];
  const seen = new Set();
  for (const raw of String(text || '').replace(/^\uFEFF/, '').split(/\r?\n/)) {
    const line = raw.trim();
    if (!line || line.startsWith('#')) continue;
    const split = line.search(/\s/);
    if (split <= 0) continue;
    const phraseText = line.slice(0, split).trim();
    const readingText = line.slice(split).trim().replace(/\s+/g, ' ');
    if (!phraseText || !readingText) continue;
    const key = `${phraseText}\n${readingText}`;
    if (seen.has(key)) continue;
    seen.add(key);
    phrases.push({ text: phraseText, reading: readingText });
  }
  return phrases;
}

ipcMain.handle('phrases:import', async () => {
  if (!(await confirmImport('匯入自訂常用詞語庫'))) return { ok: false, canceled: true };
  const picked = await dialog.showOpenDialog(win, {
    title: '匯入自訂常用詞語庫',
    filters: [{ name: '詞語庫', extensions: ['txt'] }],
    properties: ['openFile'],
  });
  if (picked.canceled || !picked.filePaths?.[0]) return { ok: false, canceled: true };
  const imported = parsePhraseLibrary(fs.readFileSync(picked.filePaths[0], 'utf8'));
  if (imported.length === 0) return { ok: false, error: '這個檔案沒有可用的詞語' };
  const current = readJson('custom-phrases.json', []);
  const before = Array.isArray(current) ? current.length : 0;
  const merged = mergePhraseLibrary(current, imported);
  writeJson('custom-phrases.json', merged);
  return { ok: true, path: picked.filePaths[0], added: Math.max(0, merged.length - before), count: merged.length };
});

ipcMain.handle('freq:status', () => {
  const stored = loadUserFreq();
  return freq.summarizeAdded(stored.added);
});

ipcMain.handle('freq:export', async () => {
  const basePath = phraseOccPath();
  if (!fs.existsSync(basePath)) return { ok: false, error: '找不到小麥詞頻表' };
  const picked = await dialog.showSaveDialog(win, {
    title: '匯出個人詞頻表',
    defaultPath: '小花輸入法-個人詞頻.txt',
    filters: [{ name: '詞頻表', extensions: ['txt'] }],
  });
  if (picked.canceled || !picked.filePath) return { ok: false, canceled: true };
  const stored = loadUserFreq();
  const merged = freq.mergePersonal(freq.readBaseFreq(basePath), stored.added);
  fs.writeFileSync(picked.filePath, freq.formatPersonal(merged), 'utf8');
  return { ok: true, path: picked.filePath, ...freq.summarizeAdded(stored.added) };
});

ipcMain.handle('freq:import', async () => {
  const basePath = phraseOccPath();
  if (!fs.existsSync(basePath)) return { ok: false, error: '找不到小麥詞頻表' };
  if (!(await confirmImport('匯入個人詞頻表'))) return { ok: false, canceled: true };
  const picked = await dialog.showOpenDialog(win, {
    title: '匯入個人詞頻表',
    filters: [{ name: '詞頻表', extensions: ['txt'] }],
    properties: ['openFile'],
  });
  if (picked.canceled || !picked.filePaths?.[0]) return { ok: false, canceled: true };
  const imported = freq.parsePhraseOcc(fs.readFileSync(picked.filePaths[0], 'utf8'));
  if (imported.size === 0) return { ok: false, error: '這個檔案沒有可用的詞頻' };
  const base = freq.readBaseFreq(basePath);
  const current = freq.mergePersonal(base, loadUserFreq().added);
  const merged = freq.mergeHigher(current, imported);
  const added = freq.deltasFromPersonal(base, merged);
  saveUserFreq(added);
  return { ok: true, path: picked.filePaths[0], ...freq.summarizeAdded(added) };
});

function normalizeExportedSymbolHotkeys(value) {
  const rows = Array.isArray(value) ? value : Array.isArray(value?.symbolHotkeys) ? value.symbolHotkeys : [];
  const seen = new Set();
  const symbolHotkeys = [];
  for (const row of rows) {
    const chord = String(row?.chord ?? '').trim();
    const symbol = [...String(row?.symbol ?? '').trim()].slice(0, 8).join('');
    if (!chord || !symbol || symbol.includes('"') || symbol.includes('\\') || seen.has(chord)) continue;
    seen.add(chord);
    symbolHotkeys.push({ chord, symbol });
  }
  return symbolHotkeys;
}

ipcMain.handle('symbol-hotkeys:export', async (_event, symbolHotkeys) => {
  const rows = normalizeExportedSymbolHotkeys(symbolHotkeys);
  if (rows.length === 0) return { ok: false, error: '目前沒有可匯出的熱鍵與符號' };
  const picked = await dialog.showSaveDialog(win, {
    title: '匯出熱鍵與符號',
    defaultPath: 'HsiaoHuaIME-symbol-hotkeys.json',
    filters: [{ name: '熱鍵與符號', extensions: ['json'] }],
  });
  if (picked.canceled || !picked.filePath) return { ok: false, canceled: true };
  fs.writeFileSync(picked.filePath, `${JSON.stringify({ symbolHotkeys: rows }, null, 2)}\n`, 'utf8');
  return { ok: true, path: picked.filePath, count: rows.length };
});

ipcMain.handle('symbol-hotkeys:import', async () => {
  if (!(await confirmImport('匯入熱鍵與符號'))) return { ok: false, canceled: true };
  const picked = await dialog.showOpenDialog(win, {
    title: '匯入熱鍵與符號',
    filters: [{ name: '熱鍵與符號', extensions: ['json'] }],
    properties: ['openFile'],
  });
  if (picked.canceled || !picked.filePaths?.[0]) return { ok: false, canceled: true };
  let parsed;
  try {
    parsed = JSON.parse(fs.readFileSync(picked.filePaths[0], 'utf8').replace(/^\uFEFF/, ''));
  } catch {
    return { ok: false, error: '這個檔案不是可用的熱鍵與符號' };
  }
  const symbolHotkeys = normalizeExportedSymbolHotkeys(parsed);
  if (symbolHotkeys.length === 0) return { ok: false, error: '這個檔案沒有可用的熱鍵與符號' };
  return { ok: true, path: picked.filePaths[0], count: symbolHotkeys.length, symbolHotkeys };
});

app.on('window-all-closed', () => app.quit());

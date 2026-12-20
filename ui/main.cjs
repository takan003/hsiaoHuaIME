const { app, BrowserWindow, ipcMain, shell } = require('electron');
const path = require('path');

const allowed = new Set([
  'https://github.com/takan003/',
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

  app.whenReady().then(() => {
    app.setAppUserModelId('wanYung.IME');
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

app.on('window-all-closed', () => app.quit());

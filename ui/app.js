const title = document.querySelector('#title');
const about = document.querySelector('#about');
const settings = document.querySelector('#settings');
const phraseList = document.querySelector('#phraseList');
const phraseSave = document.querySelector('#phraseSave');

let phrases = [];
let editing = -1;
let readingTouched = false;
let guessSerial = 0;
let hotkeys = {};
let symbolHotkeys = [];
let listeningHotkey = '';
let listenShift = false;
let heldCtrl = false;
let heldShift = false;
let heldAlt = false;
let latchedCtrl = false;
let latchedShift = false;
let latchedAlt = false;
let shiftCommitTimer = 0;

const DEFAULT_HOTKEYS = {
  toggleMode: 'Shift',
  openCandidates: 'ArrowDown',
  punctuationMenu: '`',
  restoreZhuyin: 'Ctrl+Backspace',
  restoreAllZhuyin: 'Ctrl+ArrowDown',
  fullWidth: 'Shift+Space',
};

const DEFAULT_SYMBOL_HOTKEYS = [
  { chord: 'Ctrl+,', symbol: '，' },
  { chord: 'Ctrl+.', symbol: '。' },
  { chord: "Ctrl+'", symbol: '、' },
  { chord: 'Ctrl+;', symbol: '；' },
  { chord: 'Ctrl+/', symbol: '？' },
  { chord: 'Ctrl+L', symbol: '：' },
  { chord: 'Ctrl+1', symbol: '！' },
  { chord: 'Ctrl+[', symbol: '「' },
  { chord: 'Ctrl+]', symbol: '」' },
];

const LEGACY_SYMBOL_KEYS = ['comma', 'period', 'enumeration', 'semicolon', 'question', 'colon', 'exclaim', 'quoteOpen', 'quoteClose'];

const HOTKEY_LABELS = [
  ['toggleMode', '切換中文／英文'],
  ['openCandidates', '打開候選字'],
  ['restoreZhuyin', '把前一個字還原成注音'],
  ['restoreAllZhuyin', '把所有中文字改成剛輸入的注音'],
  ['fullWidth', '切換全形／半形'],
  ['punctuationMenu', '標點選單'],
];

const UPDATE_NOTES = [
  { at: '2026.12.30 16:24', text: '修正部分程式無法用 Shift+空白 切換全形／半形的問題：低層鍵盤鉤子改用穩定的 Shift 狀態與快取的密碼欄位狀態，避免部分程式逾時漏接。' },
  { at: '2026.12.30 13:25', text: '修正「已開啟」「再繼續」「校正」等常見詞語被選成「以」「在」「釋教正用」的問題，並降低低頻詞組搶字的情況。' },
  { at: '2026.12.30 13:11', text: '修正副詞「地」被選成「的」的問題：例如「積極地除錯」會正確選「地」，「積極的態度」仍維持「的」。' },
  { at: '2026.12.30 12:52', text: '修正「有夠煩的、很煩、好煩」被選成「繁」，以及「這一句」被選成「依據」等常見說法。' },
  { at: '2026.12.30 12:38', text: '版本更新為 1.0.10：修正慣用字詞蓋過常見詞語的選詞問題，並修正「稍微、為何、多糟」等詞語選字。' },
  { at: '2026.12.30 12:15', text: '修正「多糟、很糟、太糟、好糟、真糟、最糟、更糟」等常見說法被選成「遭」的問題。' },
  { at: '2026.12.30 11:54', text: '再修正常用詞被慣用字覆蓋：詞語中的單字不再套用單字慣用，「稍微」「為何」會正確選詞；並補上「那麼糟／這麼糟」等常見詞條。' },
  { at: '2026.12.30 10:49', text: '版本更新為 1.0.9：修正嚴重的選詞錯誤問題。' },
  { at: '2026.12.30 10:37', text: '修正常見詞語被單字慣用搶走：像「為了」「遺漏」等詞典詞語會優先於先前選過的單字，不再變成「位了」「移漏」；開啟候選清單時也會把目前的詞語排在第一位。' },
  { at: '2026.12.30 09:26', text: '版本更新為 1.0.8：修改一些已知問題，並處理常見單位詞、日期時間與慣用字詞等相關字詞選用問題。' },
  { at: '2026.12.30 09:15', text: '日期時間組合詞彙：輸入「年月日時分、年月日至月日、月日至月日」或混打阿拉伯數字／中文數字時，預設轉成正確的日期時間單位，不再變成同音字；也支援先打單位再插入數字。' },
  { at: '2026.12.30 09:03', text: '修正選字後的慣用學習：選過的字詞會自動成為之後的預設選字，選過的詞語也會記入我的詞頻表；慣用學習改為預設開啟。' },
  { at: '2026.12.30 08:34', text: '阿拉伯數字或中文數字後面接「個、項、條、種」等單位詞的注音時，預設選用常用單位字，不再選成同音字。' },
  { at: '2026.12.29 10:12', text: '版本更新為 1.0.7：修正一些已知問題、更新全形／半形切換圖示、整理候選字／詞選單排版。' },
  { at: '2026.12.29 10:00', text: '候選字選單每個候選字或詞的間距增加 1/4，讓選單更寬鬆易讀。' },
  { at: '2026.12.29 09:39', text: '候選字選單間距縮小 1/3，每頁最多 10 個候選字或詞；上下鍵在第 1 個或最後 1 個再按時會換頁，不再於同頁循環。' },
  { at: '2026.12.29 09:35', text: '淺色工作列的半形／全形圖示改為與深色款一致的無外框樣式：半形為左半深色、右半灰色，全形為整格深色。' },
  { at: '2026.12.28 15:26', text: '修正密碼欄位：遇到密碼或 PIN 輸入欄位時自動放行一般英數字元，不再進入中文組字。' },
  { at: '2026.12.28 12:59', text: '版本更新為 1.0.6：修正一些已知問題、部分常用詞彙亂選字，並改善全／半形圖示辨識。' },
  { at: '2026.12.28 12:23', text: '深色工作列改用無白框的專用圖示：半形為左半白、右半深灰，全形為整格白色，不再有粗白輪廓線。' },
  { at: '2026.12.28 12:19', text: '再調整全半形角標：半形白色外框內保留更大的深色右半區塊，深色工作列下更容易分辨。' },
  { at: '2026.12.28 12:06', text: '改善深色工作列下的全半形角標：半形改為白色外框加左半填色，右半輪廓在深色背景也看得清楚。' },
  { at: '2026.12.28 11:56', text: '放大語言列的「中／英」字形與全半形角標，讓 16×16 系統匣圖示更容易辨識。' },
  { at: '2026.12.28 11:55', text: '新增「越…越…」與「愈…愈…」漸進句型：重複出現的讀音 ㄩㄝˋ／ㄩˋ 會優先選成「越」／「愈」，不再被同音字或錯誤詞組蓋掉。' },
  { at: '2026.12.26 09:58', text: '版本更新為 1.0.5，並將每次修改都必須記錄於更新資訊寫入開發鐵律。' },
  { at: '2026.12.26 09:05', text: '修正自動選字：字頻依讀音分配，未標聲調時優先本調常用字，例如「嗎、又、問」不再選成「麼、有、文」；組字中也不再跳到生僻字或生難字。' },
  { at: '2026.12.23 22:06', text: '修正候選字習慣會讓組字中的字前後跳動，例如「他」暫時變成「它」又變回來；慣用現在只影響候選順序。' },
  { at: '2026.12.23 21:45', text: '語言列圖示改為中／英搭配半形／全形四種狀態，切換全形與半形時會在右下角短暫顯示提示。' },
  { at: '2026.12.23 21:20', text: '新增小花自家詞庫增補／覆蓋層，並內建「小計」，一般安裝後即可直接使用。' },
  { at: '2026.12.23 14:53', text: '組字期間按 Delete 會刪掉游標後面的字，不會再跳回來。' },
  { at: '2026.12.23 13:40', text: '修正熱鍵設定：Ctrl 組合可以重新指定，Shift 組合與 Shift+空白全形切換會實際生效。' },
  { at: '2026.12.22 22:02', text: '設定的選用字分頁改為選字/聯想，聯想詞可在這裡開關，預設開啟。' },
  { at: '2026.12.22 21:20', text: '組字中按 ↑ 打開聯想詞，依游標前的單字或詞列出候選詞語，選取後補進目前組字。' },
  { at: '2026.12.22 09:30', text: '詞庫對得上的常用詞語會優先套用，例如顯而易見、好意思，不再被拆成意見或好意司。' },
  { at: '2026.12.22 07:10', text: '修正有標聲調時被其他聲調的詞蓋掉，以及短詞卡住後面常用詞。' },
  { at: '2026.12.22 06:40', text: '已成詞的前文不再被後文改掉，並限制有標聲調時不可跨調配詞。' },
  { at: '2026.12.21 20:17', text: '設定選單的鍵盤改為系統設定，並可選擇輸入期間使用的字型。候選字改為選用字，待用字可在這裡開關。' },
  { at: '2026.12.21 19:22', text: '組字時會在後面以半透明字顯示加權後最常用的待用字，輕按 Ctrl 可直接套用。' },
  { at: '2026.12.21 19:15', text: '說明卡片改為公開版本、安裝版本、作者姓名與程式網址。安裝版本小於公開版本時，以紅字標示有新版。' },
  { at: '2026.12.21 15:35', text: '說明視窗與設定的說明分頁會顯示公開的最新版本，有新版時可下載安裝檔。' },
  { at: '2026.12.21 11:18', text: '說明視窗與設定的說明分頁，在名稱下方加上按讚、回饋與贊助。' },
  { at: '2026.12.21 08:23', text: '組字中按 Ctrl + ↓，可把所有中文字改成剛輸入的注音。說明視窗與設定的說明分頁加上更新資訊。' },
  { at: '2026.12.21 06:44', text: '移除時可選擇是否刪除熱鍵組合、詞頻表與自訂詞語庫。' },
  { at: '2026.12.21 06:26', text: '候選字第一頁保留注音，數字前改用「第」，組字中可貼上純文字。匯入改為整合：熱鍵取代、詞頻取較高次數、自訂詞語去重後累加。' },
  { at: '2026.12.21 05:55', text: '熱鍵與符號組合可以匯出，並在另一台電腦匯入。沒有組字時，往下方向鍵交回目前的程式。' },
  { at: '2026.12.21 05:42', text: '加入可給其他電腦安裝的安裝包。' },
  { at: '2026.12.20 21:49', text: '補上多種注音排列、個人詞頻與符號表，並修正記事本送字後游標跳到行首。' },
  { at: '2026.12.20 11:58', text: '組字中的中英、標點與選字留在同一段輸入，並改名為小花輸入法、加上設定與說明視窗。' },
  { at: '2026.12.20 09:47', text: '加入可安裝的 Windows 注音輸入法。' },
  { at: '2026.12.20 07:02', text: '建立轉換引擎與本機練習場。' },
];

const UPDATE_VISIBLE_COUNT = 5;

const SHIFTED_KEYS = {
  '!': '1', '@': '2', '#': '3', $: '4', '%': '5', '^': '6', '&': '7', '*': '8', '(': '9', ')': '0',
  _: '-', '+': '=', '{': '[', '}': ']', '|': '\\', ':': ';', '"': "'", '<': ',', '>': '.', '?': '/', '~': '`',
};

function normalizeChord(chord) {
  const parts = String(chord).split('+').filter(Boolean);
  if (!parts.length) return chord;
  let key = parts.pop();
  if (key.length === 1) key = key.toLowerCase();
  if (parts.includes('Shift')) key = SHIFTED_KEYS[key] || key;
  return [...parts, key].join('+');
}

function normalizeHotkeys(value) {
  const next = { ...DEFAULT_HOTKEYS };
  if (!value || typeof value !== 'object') return next;
  for (const key of Object.keys(DEFAULT_HOTKEYS)) {
    if (typeof value[key] === 'string' && value[key].trim()) next[key] = normalizeChord(value[key].trim());
  }
  return next;
}

function normalizeSymbolHotkeys(value, legacy) {
  if (Array.isArray(value)) {
    return value.flatMap((item) => {
      const chord = typeof item?.chord === 'string' ? normalizeChord(item.chord.trim()) : '';
      const symbol = typeof item?.symbol === 'string' ? [...item.symbol.trim()].slice(0, 8).join('') : '';
      if (!chord || !symbol) return [];
      return [{ chord, symbol }];
    });
  }
  const next = DEFAULT_SYMBOL_HOTKEYS.map((item) => ({ ...item }));
  if (!legacy || typeof legacy !== 'object') return next;
  LEGACY_SYMBOL_KEYS.forEach((key, index) => {
    if (typeof legacy[key] === 'string' && legacy[key].trim()) next[index].chord = normalizeChord(legacy[key].trim());
  });
  return next;
}

function chordTaken(chord, except) {
  if (chord === 'Ctrl+Alt+,') return '符號表';
  const action = Object.entries(hotkeys).find(([id, value]) => id !== except && value === chord);
  if (action) return '界面操作';
  const symbol = symbolHotkeys.find((item, index) => `symbol:${index}` !== except && item.chord === chord);
  if (symbol) return '符號';
  return '';
}

const CODE_KEYS = {
  Space: 'Space',
  Backspace: 'Backspace',
  Enter: 'Enter',
  Tab: 'Tab',
  Escape: 'Escape',
  Backquote: '`',
  Minus: '-',
  Equal: '=',
  BracketLeft: '[',
  BracketRight: ']',
  Backslash: '\\',
  Semicolon: ';',
  Quote: "'",
  Comma: ',',
  Period: '.',
  Slash: '/',
  ArrowUp: 'ArrowUp',
  ArrowDown: 'ArrowDown',
  ArrowLeft: 'ArrowLeft',
  ArrowRight: 'ArrowRight',
  PageUp: 'PageUp',
  PageDown: 'PageDown',
  Home: 'Home',
  End: 'End',
  Insert: 'Insert',
  Delete: 'Delete',
};

function keyFromCode(code) {
  if (!code) return '';
  if (CODE_KEYS[code]) return CODE_KEYS[code];
  if (code.startsWith('Key') && code.length === 4) return code.slice(3).toLowerCase();
  if (code.startsWith('Digit') && code.length === 6) return code.slice(5);
  if (code.startsWith('Numpad') && code.length === 7 && code[6] >= '0' && code[6] <= '9') return code.slice(6);
  return '';
}

function keyFromEvent(event) {
  const raw = event.key === ' ' ? 'Space' : event.key;
  if (raw && raw !== 'Process' && raw !== 'Unidentified' && raw !== 'Dead') return raw;
  return keyFromCode(event.code);
}

function chordFromEvent(event) {
  const parts = [];
  if (event.ctrlKey || heldCtrl || latchedCtrl) parts.push('Ctrl');
  if (event.shiftKey || heldShift || latchedShift) parts.push('Shift');
  if (event.altKey || heldAlt || latchedAlt) parts.push('Alt');
  let key = keyFromEvent(event);
  if (!key || key === 'Process' || key === 'Unidentified' || key === 'Dead') return '';
  if (key === 'Control' || key === 'Shift' || key === 'Alt' || key === 'Meta') return '';
  parts.push(key);
  return normalizeChord(parts.join('+'));
}

function clearShiftCommit() {
  if (!shiftCommitTimer) return;
  clearTimeout(shiftCommitTimer);
  shiftCommitTimer = 0;
}

function beginHotkeyListen(id) {
  clearShiftCommit();
  listeningHotkey = id;
  listenShift = false;
  latchedCtrl = heldCtrl;
  latchedShift = heldShift;
  latchedAlt = heldAlt;
}

function finishHotkey(chord) {
  clearShiftCommit();
  chord = chord ? normalizeChord(chord) : '';
  if (!listeningHotkey || !chord) return false;
  const taken = chordTaken(chord, listeningHotkey);
  const status = listeningHotkey.startsWith('symbol:') ? '#symbolHotkeyStatus' : '#hotkeyStatus';
  if (taken) {
    document.querySelector(status).textContent = '這個熱鍵已經用在其他功能';
    return false;
  }
  if (listeningHotkey.startsWith('symbol:')) {
    const index = Number(listeningHotkey.slice('symbol:'.length));
    if (symbolHotkeys[index]) symbolHotkeys[index].chord = chord;
  } else {
    hotkeys[listeningHotkey] = chord;
  }
  listeningHotkey = '';
  listenShift = false;
  latchedCtrl = false;
  latchedShift = false;
  latchedAlt = false;
  document.querySelector('#hotkeyStatus').textContent = '';
  document.querySelector('#symbolHotkeyStatus').textContent = '';
  renderHotkeys();
  saveHotkeys();
  fitWindow();
  return true;
}

function renderHotkeys() {
  const list = document.querySelector('#hotkeyList');
  list.replaceChildren();
  for (const [id, label] of HOTKEY_LABELS) {
    const item = document.createElement('li');
    const button = document.createElement('button');
    button.type = 'button';
    button.className = 'hotkey-bind';
    button.dataset.hotkey = id;
    button.textContent = listeningHotkey === id ? '請按新的熱鍵' : hotkeys[id];
    if (listeningHotkey === id) button.classList.add('listening');
    button.addEventListener('click', () => {
      beginHotkeyListen(id);
      document.querySelector('#hotkeyStatus').textContent = '';
      renderHotkeys();
      fitWindow();
    });
    const text = document.createElement('span');
    text.textContent = label;
    item.append(button, text);
    list.append(item);
  }
  renderSymbolHotkeys();
}

function renderSymbolHotkeys() {
  const list = document.querySelector('#symbolHotkeyList');
  list.replaceChildren();
  symbolHotkeys.forEach((entry, index) => {
    const item = document.createElement('li');
    const button = document.createElement('button');
    button.type = 'button';
    button.className = 'hotkey-bind';
    const listenId = `symbol:${index}`;
    button.textContent = listeningHotkey === listenId ? '請按新的熱鍵' : (entry.chord || '設定熱鍵');
    if (listeningHotkey === listenId) button.classList.add('listening');
    button.addEventListener('click', () => {
      beginHotkeyListen(listenId);
      document.querySelector('#symbolHotkeyStatus').textContent = '';
      renderHotkeys();
      fitWindow();
    });
    const colon = document.createElement('span');
    colon.textContent = '：';
    const symbol = document.createElement('input');
    symbol.type = 'text';
    symbol.maxLength = 8;
    symbol.value = entry.symbol;
    symbol.setAttribute('aria-label', '符號');
    symbol.addEventListener('change', () => {
      const next = [...symbol.value.trim()].slice(0, 8).join('');
      if (!next || next.includes('"') || next.includes('\\')) {
        symbol.value = entry.symbol;
        document.querySelector('#symbolHotkeyStatus').textContent = '符號不能空白';
        return;
      }
      entry.symbol = next;
      document.querySelector('#symbolHotkeyStatus').textContent = '';
      saveHotkeys();
    });
    const remove = document.createElement('button');
    remove.type = 'button';
    remove.dataset.remove = 'true';
    remove.textContent = '刪除';
    remove.addEventListener('click', () => {
      symbolHotkeys.splice(index, 1);
      listeningHotkey = '';
      renderHotkeys();
      saveHotkeys();
      fitWindow();
    });
    item.append(button, colon, symbol, remove);
    list.append(item);
  });
}

function saveHotkeys() {
  window.hsiaoHua.saveSettings(currentSettings());
}

function updateStamp(value) {
  return String(value || '').replace(/[^\d]/g, '');
}

function renderUpdates() {
  const notes = [...UPDATE_NOTES].sort((left, right) => updateStamp(right.at).localeCompare(updateStamp(left.at)));
  document.querySelectorAll('.update-list').forEach((list) => {
    list.replaceChildren();
    for (const note of notes) {
      const item = document.createElement('li');
      const time = document.createElement('time');
      time.dateTime = note.at.replace(/\./g, '-').replace(' ', 'T');
      time.textContent = note.at;
      const text = document.createElement('span');
      text.textContent = note.text;
      item.append(time, text);
      list.append(item);
    }
  });
  capUpdateLists();
}

function capUpdateLists() {
  document.querySelectorAll('.update-list').forEach((list) => {
    const items = [...list.children];
    list.style.maxHeight = '';
    list.classList.toggle('scrollable', items.length > UPDATE_VISIBLE_COUNT);
    if (items.length <= UPDATE_VISIBLE_COUNT || list.clientWidth === 0) return;
    const apply = () => {
      const first = items[0].getBoundingClientRect();
      const lastVisible = items[UPDATE_VISIBLE_COUNT - 1].getBoundingClientRect();
      list.style.maxHeight = `${Math.ceil(lastVisible.bottom - first.top)}px`;
    };
    apply();
    apply();
  });
}

function showTab(name) {
  document.querySelectorAll('.tab').forEach((tab) => {
    const active = tab.dataset.tab === name;
    tab.classList.toggle('active', active);
    tab.setAttribute('aria-selected', active ? 'true' : 'false');
  });
  document.querySelectorAll('.tab-panel').forEach((panel) => {
    panel.hidden = panel.dataset.panel !== name;
  });
  requestAnimationFrame(() => {
    capUpdateLists();
    fitWindow();
  });
}

function fitWindow() {
  if (!window.hsiaoHua?.fit) return;
  const root = document.querySelector('.window');
  window.hsiaoHua.fit({
    width: Math.ceil(root.getBoundingClientRect().width),
    height: Math.ceil(root.getBoundingClientRect().height),
  });
}

function currentSettings() {
  return {
    layout: document.querySelector('#layout').value,
    emoji: document.querySelector('#emoji').checked,
    rareChars: document.querySelector('#rareChars').checked,
    candidateHabit: document.querySelector('#candidateHabit').checked,
    association: document.querySelector('#association').value,
    associationHabit: document.querySelector('#associationHabit').checked,
    customHabit: document.querySelector('#customHabit').checked,
    phraseCandidates: document.querySelector('#phraseCandidates').checked,
    associationMenu: document.querySelector('#associationMenu').checked,
    inputFont: document.querySelector('#inputFont').value || 'Microsoft JhengHei UI',
    mcbWeight: clampWeight(document.querySelector('#mcbWeight').value, 40),
    mineWeight: clampWeight(document.querySelector('#mineWeight').value, 60),
    symbolTable: document.querySelector('input[name="symbolTable"]:checked')?.value === 'win11' ? 'win11' : 'win10',
    hotkeys: normalizeHotkeys(hotkeys),
    symbolHotkeys: symbolHotkeys.filter((item) => item.chord && item.symbol).map((item) => ({ chord: item.chord, symbol: item.symbol })),
  };
}

function clampWeight(value, fallback) {
  const number = Number(value);
  if (!Number.isFinite(number)) return fallback;
  return Math.max(0, Math.min(100, Math.round(number)));
}

async function fillFontChoices() {
  const select = document.querySelector('#inputFont');
  const fonts = window.hsiaoHua?.listFonts ? await window.hsiaoHua.listFonts() : ['Microsoft JhengHei UI'];
  const names = [...new Set((fonts || []).filter((name) => typeof name === 'string' && name.trim()))];
  if (!names.includes('Microsoft JhengHei UI')) names.unshift('Microsoft JhengHei UI');
  select.replaceChildren();
  for (const name of names) {
    const option = document.createElement('option');
    option.value = name;
    option.textContent = name;
    option.style.fontFamily = `"${name}"`;
    select.append(option);
  }
}

function fillSettings(data) {
  document.querySelector('#layout').value = data.layout || 'daqian';
  document.querySelector('#emoji').checked = data.emoji !== false;
  document.querySelector('#rareChars').checked = data.rareChars !== false;
  document.querySelector('#candidateHabit').checked = Boolean(data.candidateHabit);
  document.querySelector('#association').value = data.association || 'forward';
  document.querySelector('#associationHabit').checked = Boolean(data.associationHabit);
  document.querySelector('#customHabit').checked = Boolean(data.customHabit);
  document.querySelector('#phraseCandidates').checked = data.phraseCandidates !== false;
  document.querySelector('#associationMenu').checked = data.associationMenu !== false;
  const fontSelect = document.querySelector('#inputFont');
  const fontName = data.inputFont || 'Microsoft JhengHei UI';
  if (![...fontSelect.options].some((option) => option.value === fontName)) {
    const option = document.createElement('option');
    option.value = fontName;
    option.textContent = fontName;
    option.style.fontFamily = `"${fontName}"`;
    fontSelect.append(option);
  }
  fontSelect.value = fontName;
  fontSelect.style.fontFamily = `"${fontName}"`;
  document.querySelector('#mcbWeight').value = String(clampWeight(data.mcbWeight, 40));
  document.querySelector('#mineWeight').value = String(clampWeight(data.mineWeight, 60));
  const symbolTable = data.symbolTable === 'win11' ? 'win11' : 'win10';
  document.querySelectorAll('input[name="symbolTable"]').forEach((input) => {
    input.checked = input.value === symbolTable;
  });
  hotkeys = normalizeHotkeys(data.hotkeys);
  symbolHotkeys = normalizeSymbolHotkeys(data.symbolHotkeys, data.hotkeys);
  listeningHotkey = '';
  renderHotkeys();
}

function normalizeReading(input) {
  const text = input.trim().replace(/\s+/g, '');
  if (!text) return '';
  if (input.trim().includes(' ')) return input.trim().replace(/\s+/g, ' ');
  const syllables = [];
  let current = '';
  const initials = 'ㄅㄆㄇㄈㄉㄊㄋㄌㄍㄎㄏㄐㄑㄒㄓㄔㄕㄖㄗㄘㄙ';
  const medials = 'ㄧㄨㄩ';
  const finals = 'ㄚㄛㄜㄝㄞㄟㄠㄡㄢㄣㄤㄥㄦ';
  const tones = 'ˊˇˋ˙';
  for (const symbol of text) {
    const startsNew = current && (
      tones.includes(current.at(-1)) ||
      (initials.includes(symbol) && current) ||
      (medials.includes(symbol) && (medials.includes(current.at(-1)) || finals.includes(current.at(-1)))) ||
      (finals.includes(symbol) && finals.includes(current.at(-1)))
    );
    if (startsNew) {
      syllables.push(current);
      current = symbol;
    } else {
      current += symbol;
    }
  }
  if (current) syllables.push(current);
  return syllables.join(' ');
}

function renderFreqStatus(status) {
  const words = Number(status?.words) || 0;
  const uses = Number(status?.uses) || 0;
  document.querySelector('#freqStatus').textContent = words
    ? `已累加 ${words} 個詞語，共 ${uses} 次`
    : '尚未累加，目前與小麥詞頻表相同';
}

function renderPhrases() {
  phraseList.replaceChildren();
  phrases.forEach((phrase, index) => {
    const item = document.createElement('li');
    const label = document.createElement('span');
    label.textContent = `${phrase.text}　${phrase.reading}`;
    const actions = document.createElement('span');
    const edit = document.createElement('button');
    edit.type = 'button';
    edit.textContent = '修改';
    edit.addEventListener('click', () => {
      editing = index;
      readingTouched = true;
      document.querySelector('#phraseText').value = phrase.text;
      document.querySelector('#phraseReading').value = phrase.reading;
      phraseSave.textContent = '儲存';
    });
    const remove = document.createElement('button');
    remove.type = 'button';
    remove.textContent = '刪除';
    remove.addEventListener('click', async () => {
      phrases.splice(index, 1);
      await window.hsiaoHua.savePhrases(phrases);
      renderPhrases();
      fitWindow();
    });
    actions.append(edit, remove);
    item.append(label, actions);
    phraseList.append(item);
  });
}

function versionNumber(value) {
  const match = String(value || '').trim().replace(/^v/i, '').match(/^(\d+)\.(\d+)\.(\d+)/);
  return match ? match[0] : '';
}

function renderInstalledVersion(installed, newer) {
  const text = versionNumber(installed) || '1.0.10';
  document.querySelectorAll('.installed-version').forEach((node) => {
    node.replaceChildren(document.createTextNode(text));
    if (!newer) return;
    const mark = document.createElement('span');
    mark.className = 'has-update';
    mark.textContent = ' (有新版)';
    node.append(mark);
  });
}

function renderLatestVersion(result) {
  const publicText = result?.ok ? versionNumber(result.latest) : '';
  document.querySelectorAll('.public-version').forEach((node) => {
    node.textContent = publicText || '暫時無法取得';
  });
  renderInstalledVersion(result?.current, Boolean(result?.ok && result.newer));
  document.querySelectorAll('.version-download').forEach((row) => {
    const button = row.querySelector('button');
    const url = result?.ok && result.newer ? (result.download || result.page) : '';
    row.hidden = !url;
    if (!button) return;
    button.dataset.url = url;
    button.onclick = () => {
      if (url) window.hsiaoHua?.open(url);
    };
  });
}

async function checkLatestVersion() {
  if (!window.hsiaoHua?.checkLatest) {
    document.querySelectorAll('.public-version').forEach((node) => {
      node.textContent = '尚未檢查';
    });
    renderInstalledVersion('1.0.10', false);
    document.querySelectorAll('.version-download').forEach((row) => {
      row.hidden = true;
    });
    return;
  }
  document.querySelectorAll('.public-version').forEach((node) => {
    node.textContent = '檢查中…';
  });
  renderInstalledVersion(document.querySelector('.installed-version')?.textContent, false);
  document.querySelectorAll('.version-download').forEach((row) => {
    row.hidden = true;
  });
  try {
    renderLatestVersion(await window.hsiaoHua.checkLatest());
  } catch {
    renderLatestVersion({ ok: false, current: document.querySelector('.installed-version')?.textContent });
  }
  requestAnimationFrame(() => {
    capUpdateLists();
    fitWindow();
  });
}

async function show(page) {
  const settingsPage = page === 'settings';
  about.hidden = settingsPage;
  settings.hidden = !settingsPage;
  title.textContent = settingsPage ? '設定' : '說明';
  document.title = settingsPage ? '小花輸入法設定' : '小花輸入法說明';
  renderUpdates();
  checkLatestVersion();
  if (settingsPage) {
    if (window.hsiaoHua?.loadSettings) {
      await fillFontChoices();
      fillSettings(await window.hsiaoHua.loadSettings());
      phrases = await window.hsiaoHua.loadPhrases();
      renderPhrases();
      renderFreqStatus(await window.hsiaoHua.freqStatus());
    }
    showTab(document.querySelector('.tab.active')?.dataset.tab || 'about');
    return;
  }
  requestAnimationFrame(() => {
    capUpdateLists();
    fitWindow();
  });
}

const initial = new URLSearchParams(location.search).get('page');
show(initial === 'settings' ? 'settings' : 'about');

document.querySelector('#close').addEventListener('click', () => window.hsiaoHua?.close());
document.querySelectorAll('.tab').forEach((tab) => {
  tab.addEventListener('click', () => showTab(tab.dataset.tab));
});
document.querySelectorAll('[data-url]').forEach((button) => {
  button.addEventListener('click', () => window.hsiaoHua?.open(button.dataset.url));
});
document.querySelectorAll('#settings select, #settings input[type="checkbox"], #settings input[type="number"], #settings input[type="radio"]').forEach((control) => {
  control.addEventListener('change', () => {
    if (control.id === 'inputFont') control.style.fontFamily = `"${control.value}"`;
    window.hsiaoHua.saveSettings(currentSettings());
  });
});
document.querySelector('#freqExport').addEventListener('click', async () => {
  const result = await window.hsiaoHua.exportFreq();
  if (result?.ok) renderFreqStatus(result);
  if (result?.error) document.querySelector('#freqStatus').textContent = result.error;
  fitWindow();
});
document.querySelector('#phraseExport').addEventListener('click', async () => {
  const result = await window.hsiaoHua.exportPhrases();
  const status = document.querySelector('#phraseStatus');
  if (result?.ok) status.textContent = `已匯出 ${result.count} 個詞語`;
  if (result?.error) status.textContent = result.error;
  fitWindow();
});
document.querySelector('#phraseImport').addEventListener('click', async () => {
  const result = await window.hsiaoHua.importPhrases();
  const status = document.querySelector('#phraseStatus');
  if (result?.ok) {
    phrases = await window.hsiaoHua.loadPhrases();
    editing = -1;
    readingTouched = false;
    phraseSave.textContent = '新增';
    document.querySelector('#phraseText').value = '';
    document.querySelector('#phraseReading').value = '';
    renderPhrases();
    status.textContent = result.added
      ? `已整合，新增 ${result.added} 個詞語，目前共 ${result.count} 個`
      : `已整合，相同詞語沒有重複加入，目前共 ${result.count} 個`;
  }
  if (result?.error) status.textContent = result.error;
  fitWindow();
});
document.querySelector('#hotkeyReset').addEventListener('click', () => {
  hotkeys = { ...DEFAULT_HOTKEYS };
  listeningHotkey = '';
  document.querySelector('#hotkeyStatus').textContent = '已恢復預設熱鍵';
  renderHotkeys();
  saveHotkeys();
  fitWindow();
});
document.querySelector('#symbolHotkeyReset').addEventListener('click', () => {
  symbolHotkeys = DEFAULT_SYMBOL_HOTKEYS.map((item) => ({ ...item }));
  listeningHotkey = '';
  document.querySelector('#symbolHotkeyStatus').textContent = '已恢復預設符號熱鍵';
  renderHotkeys();
  saveHotkeys();
  fitWindow();
});
document.querySelector('#symbolHotkeyExport').addEventListener('click', async () => {
  const result = await window.hsiaoHua.exportSymbolHotkeys(currentSettings().symbolHotkeys);
  const status = document.querySelector('#symbolTransferStatus');
  if (result?.ok) status.textContent = `已匯出 ${result.count} 組熱鍵與符號`;
  if (result?.error) status.textContent = result.error;
  fitWindow();
});
document.querySelector('#symbolHotkeyImport').addEventListener('click', async () => {
  const result = await window.hsiaoHua.importSymbolHotkeys();
  const status = document.querySelector('#symbolTransferStatus');
  if (result?.ok) {
    const previous = symbolHotkeys;
    const next = [];
    symbolHotkeys = next;
    for (const item of normalizeSymbolHotkeys(result.symbolHotkeys, hotkeys)) {
      if (!item.chord || !item.symbol || item.symbol.includes('"') || item.symbol.includes('\\')) continue;
      if (chordTaken(item.chord)) continue;
      next.push(item);
    }
    if (next.length === 0) {
      symbolHotkeys = previous;
      status.textContent = '這個檔案沒有可用的熱鍵與符號';
    } else {
      listeningHotkey = '';
      renderHotkeys();
      saveHotkeys();
      status.textContent = `已匯入 ${next.length} 組熱鍵與符號`;
    }
  }
  if (result?.error) status.textContent = result.error;
  fitWindow();
});
document.querySelector('#symbolHotkeyAdd').addEventListener('click', () => {
  symbolHotkeys.push({ chord: '', symbol: '' });
  beginHotkeyListen(`symbol:${symbolHotkeys.length - 1}`);
  document.querySelector('#symbolHotkeyStatus').textContent = '請按下新的熱鍵，再填入符號';
  renderHotkeys();
  fitWindow();
});
window.addEventListener('keydown', (event) => {
  if (event.key === 'Control') {
    heldCtrl = true;
    if (listeningHotkey) latchedCtrl = true;
  }
  if (event.key === 'Shift') {
    heldShift = true;
    if (listeningHotkey) latchedShift = true;
  }
  if (event.key === 'Alt') {
    heldAlt = true;
    if (listeningHotkey) latchedAlt = true;
  }
  if (!listeningHotkey) return;
  event.preventDefault();
  if (event.key === 'Escape' || event.code === 'Escape') {
    clearShiftCommit();
    listeningHotkey = '';
    listenShift = false;
    renderHotkeys();
    fitWindow();
    return;
  }
  if (event.key === 'Shift') {
    listenShift = true;
    return;
  }
  if (event.key === 'Control' || event.key === 'Alt' || event.key === 'Meta') return;
  listenShift = false;
  clearShiftCommit();
  finishHotkey(chordFromEvent(event));
});
window.addEventListener('keyup', (event) => {
  if (event.key === 'Control') heldCtrl = false;
  if (event.key === 'Shift') heldShift = false;
  if (event.key === 'Alt') heldAlt = false;
  if (!listeningHotkey) return;
  if (event.key === 'Shift' && listenShift) {
    // Shift+Space can release Shift before Space arrives. Wait briefly so the
    // chord is not saved as a bare Shift tap.
    clearShiftCommit();
    shiftCommitTimer = setTimeout(() => {
      shiftCommitTimer = 0;
      if (listeningHotkey && listenShift) finishHotkey('Shift');
    }, 80);
    return;
  }
  if (event.key === 'Control' || event.key === 'Alt' || event.key === 'Meta') return;
  // The IME eats key-down for Zhuyin keys and for Ctrl/Shift+Space, so the
  // settings window often sees only the key-up.
  listenShift = false;
  const chord = chordFromEvent(event);
  if (chord) finishHotkey(chord);
});
document.querySelector('#freqImport').addEventListener('click', async () => {
  const result = await window.hsiaoHua.importFreq();
  if (result?.ok) renderFreqStatus(result);
  if (result?.error) document.querySelector('#freqStatus').textContent = result.error;
  fitWindow();
});
async function fillGuessedReading() {
  const textInput = document.querySelector('#phraseText');
  const readingInput = document.querySelector('#phraseReading');
  if (readingTouched && readingInput.value.trim()) return;
  const serial = ++guessSerial;
  const guessed = await window.hsiaoHua.guessReading(textInput.value);
  if (serial !== guessSerial) return;
  if (readingTouched && readingInput.value.trim()) return;
  readingInput.value = guessed || '';
}

document.querySelector('#phraseText').addEventListener('input', () => {
  readingTouched = false;
  fillGuessedReading();
});
document.querySelector('#phraseText').addEventListener('blur', () => {
  fillGuessedReading();
});
document.querySelector('#phraseReading').addEventListener('input', () => {
  readingTouched = true;
});
phraseSave.addEventListener('click', async () => {
  const text = document.querySelector('#phraseText').value.trim();
  let reading = normalizeReading(document.querySelector('#phraseReading').value);
  if (!reading) reading = normalizeReading(await window.hsiaoHua.guessReading(text));
  if (!text || !reading) return;
  if (editing >= 0) phrases[editing] = { text, reading };
  else phrases.push({ text, reading });
  editing = -1;
  readingTouched = false;
  phraseSave.textContent = '新增';
  document.querySelector('#phraseText').value = '';
  document.querySelector('#phraseReading').value = '';
  await window.hsiaoHua.savePhrases(phrases);
  renderPhrases();
  fitWindow();
});
window.hsiaoHua?.onPage(show);
document.querySelectorAll('.logo').forEach((image) => {
  if (image.complete) return;
  image.addEventListener('load', fitWindow);
});

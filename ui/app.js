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

const DEFAULT_HOTKEYS = {
  toggleMode: 'Shift',
  openCandidates: 'ArrowDown',
  punctuationMenu: '`',
  restoreZhuyin: 'Ctrl+Backspace',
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
  ['fullWidth', '切換全形／半形'],
  ['punctuationMenu', '標點選單'],
];

function normalizeChord(chord) {
  const parts = String(chord).split('+').filter(Boolean);
  if (!parts.length) return chord;
  const key = parts.pop();
  return [...parts, key.length === 1 ? key.toLowerCase() : key].join('+');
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

function chordFromEvent(event) {
  const parts = [];
  if (event.ctrlKey) parts.push('Ctrl');
  if (event.shiftKey) parts.push('Shift');
  if (event.altKey) parts.push('Alt');
  let key = event.key === ' ' ? 'Space' : event.key;
  if (key.length === 1) key = key.toLowerCase();
  parts.push(key);
  return parts.join('+');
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
      listeningHotkey = id;
      listenShift = false;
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
      listeningHotkey = listenId;
      listenShift = false;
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
  window.wanyung.saveSettings(currentSettings());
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
  requestAnimationFrame(fitWindow);
}

function fitWindow() {
  const root = document.querySelector('.window');
  window.wanyung.fit({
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

function fillSettings(data) {
  document.querySelector('#layout').value = data.layout || 'daqian';
  document.querySelector('#emoji').checked = data.emoji !== false;
  document.querySelector('#rareChars').checked = data.rareChars !== false;
  document.querySelector('#candidateHabit').checked = Boolean(data.candidateHabit);
  document.querySelector('#association').value = data.association || 'forward';
  document.querySelector('#associationHabit').checked = Boolean(data.associationHabit);
  document.querySelector('#customHabit').checked = Boolean(data.customHabit);
  document.querySelector('#phraseCandidates').checked = data.phraseCandidates !== false;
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
      await window.wanyung.savePhrases(phrases);
      renderPhrases();
      fitWindow();
    });
    actions.append(edit, remove);
    item.append(label, actions);
    phraseList.append(item);
  });
}

async function show(page) {
  const settingsPage = page === 'settings';
  about.hidden = settingsPage;
  settings.hidden = !settingsPage;
  title.textContent = settingsPage ? '設定' : '說明';
  document.title = settingsPage ? '小花輸入法設定' : '小花輸入法說明';
  if (settingsPage) {
    fillSettings(await window.wanyung.loadSettings());
    phrases = await window.wanyung.loadPhrases();
    renderPhrases();
    renderFreqStatus(await window.wanyung.freqStatus());
    showTab(document.querySelector('.tab.active')?.dataset.tab || 'about');
    return;
  }
  requestAnimationFrame(fitWindow);
}

const initial = new URLSearchParams(location.search).get('page');
show(initial === 'settings' ? 'settings' : 'about');

document.querySelector('#close').addEventListener('click', () => window.wanyung.close());
document.querySelectorAll('.tab').forEach((tab) => {
  tab.addEventListener('click', () => showTab(tab.dataset.tab));
});
document.querySelectorAll('[data-url]').forEach((button) => {
  button.addEventListener('click', () => window.wanyung.open(button.dataset.url));
});
document.querySelectorAll('#settings select, #settings input[type="checkbox"], #settings input[type="number"], #settings input[type="radio"]').forEach((control) => {
  control.addEventListener('change', () => window.wanyung.saveSettings(currentSettings()));
});
document.querySelector('#freqExport').addEventListener('click', async () => {
  const result = await window.wanyung.exportFreq();
  if (result?.ok) renderFreqStatus(result);
  if (result?.error) document.querySelector('#freqStatus').textContent = result.error;
  fitWindow();
});
document.querySelector('#phraseExport').addEventListener('click', async () => {
  const result = await window.wanyung.exportPhrases();
  const status = document.querySelector('#phraseStatus');
  if (result?.ok) status.textContent = `已匯出 ${result.count} 個詞語`;
  if (result?.error) status.textContent = result.error;
  fitWindow();
});
document.querySelector('#phraseImport').addEventListener('click', async () => {
  const result = await window.wanyung.importPhrases();
  const status = document.querySelector('#phraseStatus');
  if (result?.ok) {
    phrases = await window.wanyung.loadPhrases();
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
  const result = await window.wanyung.exportSymbolHotkeys(currentSettings().symbolHotkeys);
  const status = document.querySelector('#symbolTransferStatus');
  if (result?.ok) status.textContent = `已匯出 ${result.count} 組熱鍵與符號`;
  if (result?.error) status.textContent = result.error;
  fitWindow();
});
document.querySelector('#symbolHotkeyImport').addEventListener('click', async () => {
  const result = await window.wanyung.importSymbolHotkeys();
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
  listeningHotkey = `symbol:${symbolHotkeys.length - 1}`;
  listenShift = false;
  document.querySelector('#symbolHotkeyStatus').textContent = '請按下新的熱鍵，再填入符號';
  renderHotkeys();
  fitWindow();
});
window.addEventListener('keydown', (event) => {
  if (!listeningHotkey) return;
  event.preventDefault();
  if (event.key === 'Escape') {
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
  const chord = chordFromEvent(event);
  const taken = chordTaken(chord, listeningHotkey);
  const status = listeningHotkey.startsWith('symbol:') ? '#symbolHotkeyStatus' : '#hotkeyStatus';
  if (taken) {
    document.querySelector(status).textContent = '這個熱鍵已經用在其他功能';
    return;
  }
  if (listeningHotkey.startsWith('symbol:')) {
    const index = Number(listeningHotkey.slice('symbol:'.length));
    if (symbolHotkeys[index]) symbolHotkeys[index].chord = chord;
  } else {
    hotkeys[listeningHotkey] = chord;
  }
  listeningHotkey = '';
  document.querySelector('#hotkeyStatus').textContent = '';
  document.querySelector('#symbolHotkeyStatus').textContent = '';
  renderHotkeys();
  saveHotkeys();
  fitWindow();
});
window.addEventListener('keyup', (event) => {
  if (!listeningHotkey || event.key !== 'Shift' || !listenShift) return;
  listenShift = false;
  const taken = chordTaken('Shift', listeningHotkey);
  const status = listeningHotkey.startsWith('symbol:') ? '#symbolHotkeyStatus' : '#hotkeyStatus';
  if (taken) {
    document.querySelector(status).textContent = '這個熱鍵已經用在其他功能';
    return;
  }
  if (listeningHotkey.startsWith('symbol:')) {
    const index = Number(listeningHotkey.slice('symbol:'.length));
    if (symbolHotkeys[index]) symbolHotkeys[index].chord = 'Shift';
  } else {
    hotkeys[listeningHotkey] = 'Shift';
  }
  listeningHotkey = '';
  document.querySelector('#hotkeyStatus').textContent = '';
  renderHotkeys();
  saveHotkeys();
  fitWindow();
});
document.querySelector('#freqImport').addEventListener('click', async () => {
  const result = await window.wanyung.importFreq();
  if (result?.ok) renderFreqStatus(result);
  if (result?.error) document.querySelector('#freqStatus').textContent = result.error;
  fitWindow();
});
async function fillGuessedReading() {
  const textInput = document.querySelector('#phraseText');
  const readingInput = document.querySelector('#phraseReading');
  if (readingTouched && readingInput.value.trim()) return;
  const serial = ++guessSerial;
  const guessed = await window.wanyung.guessReading(textInput.value);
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
  if (!reading) reading = normalizeReading(await window.wanyung.guessReading(text));
  if (!text || !reading) return;
  if (editing >= 0) phrases[editing] = { text, reading };
  else phrases.push({ text, reading });
  editing = -1;
  readingTouched = false;
  phraseSave.textContent = '新增';
  document.querySelector('#phraseText').value = '';
  document.querySelector('#phraseReading').value = '';
  await window.wanyung.savePhrases(phrases);
  renderPhrases();
  fitWindow();
});
window.wanyung.onPage(show);
document.querySelectorAll('.logo').forEach((image) => {
  if (image.complete) return;
  image.addEventListener('load', fitWindow);
});

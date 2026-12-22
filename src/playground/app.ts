import { CANDIDATE_PAGE_SIZE, Composer } from '../engine/composer.js';
import { Dictionary } from '../engine/dictionary.js';
import type { ComposerState, DictionaryData } from '../engine/types.js';

const editor = document.querySelector<HTMLTextAreaElement>('#editor')!;
const modeEl = document.querySelector('#mode')!;
const widthEl = document.querySelector('#width')!;
const compositionEl = document.querySelector('#composition')!;
const preeditEl = document.querySelector('#preedit')!;
const candidatesEl = document.querySelector('#candidates')!;
const symbolPad = document.querySelector<HTMLElement>('#symbolPad')!;

const WIN10_SYMBOLS: Record<string, string> = {
  '`': '€', '1': '┌', '2': '┬', '3': '┐', '4': '〝', '5': '〞', '6': '‘', '7': '’', '8': '“', '9': '”',
  '0': '『', '-': '』', '=': '「', '\\': '」', q: '├', w: '┼', e: '┤', r: '※', t: '〈', y: '〉', u: '《',
  i: '》', o: '【', p: '】', '[': '〔', ']': '〕', a: '└', s: '┴', d: '┘', f: '○', g: '●', h: '↑', j: '↓',
  k: '！', l: '：', ';': '；', "'": '、', z: '—', x: '│', c: '◎', v: '§', b: '←', n: '→', m: '。',
  ',': '，', '.': '‧', '/': '？',
};

const WIN11_ROWS = [
  [...'，、。．；：？！…‥·—–｜'],
  [...'（）｛｝［］【】《》〈〉「」『』'],
  [...'〔〕︵︶︷︸︹︺＃＆＊※§〃○●'],
  [...'△▲◎☆★◇◆□■▽▼㊣＿'],
];
let symbolTableOpen = false;
let symbolTableKind: 'win10' | 'win11' = 'win10';
let swallowPadKey = '';

const WIN10_CODE_KEYS: Record<string, string> = {
  Backquote: '`', Digit1: '1', Digit2: '2', Digit3: '3', Digit4: '4', Digit5: '5',
  Digit6: '6', Digit7: '7', Digit8: '8', Digit9: '9', Digit0: '0', Minus: '-', Equal: '=',
  Backslash: '\\', KeyQ: 'q', KeyW: 'w', KeyE: 'e', KeyR: 'r', KeyT: 't', KeyY: 'y',
  KeyU: 'u', KeyI: 'i', KeyO: 'o', KeyP: 'p', BracketLeft: '[', BracketRight: ']',
  KeyA: 'a', KeyS: 's', KeyD: 'd', KeyF: 'f', KeyG: 'g', KeyH: 'h', KeyJ: 'j', KeyK: 'k',
  KeyL: 'l', Semicolon: ';', Quote: "'", KeyZ: 'z', KeyX: 'x', KeyC: 'c', KeyV: 'v',
  KeyB: 'b', KeyN: 'n', KeyM: 'm', Comma: ',', Period: '.', Slash: '/',
};

const data = (await fetch('/dict.json').then((res) => res.json())) as DictionaryData;
const composer = new Composer(new Dictionary(data));

function render(state: ComposerState): void {
  modeEl.textContent = state.mode === 'zh' ? '中文' : '英文';
  widthEl.textContent = state.fullWidth ? '全形' : '半形';
  compositionEl.replaceChildren();
  if (state.composition) {
    compositionEl.append(state.composition);
  } else {
    compositionEl.textContent = '（尚未輸入）';
  }
  preeditEl.replaceChildren();
  if (state.candidatesOpen && state.targetText && !state.associationOpen) {
    const chars = [...state.composition];
    const target = [...state.targetText];
    preeditEl.textContent = `${chars.slice(0, state.targetOffset).join('')}【${target.join('')}】${chars.slice(state.targetOffset + target.length).join('')}`;
  } else {
    preeditEl.append(state.composition);
  }
  candidatesEl.replaceChildren();
  if (state.candidatesOpen) {
    const pageStart = Math.floor(state.candidateIndex / CANDIDATE_PAGE_SIZE) * CANDIDATE_PAGE_SIZE;
    state.candidates.slice(pageStart, pageStart + CANDIDATE_PAGE_SIZE).forEach((candidate, index) => {
      const absolute = pageStart + index;
      const item = document.createElement('li');
      item.textContent = `${index + 1} ${candidate.text}`;
      if (absolute === state.candidateIndex) item.classList.add('active');
      item.addEventListener('mousedown', (event) => {
        event.preventDefault();
        composer.chooseCandidate(absolute);
        apply(composer.getState());
      });
      candidatesEl.append(item);
    });
    if (state.candidates.length > CANDIDATE_PAGE_SIZE) {
      const pages = Math.ceil(state.candidates.length / CANDIDATE_PAGE_SIZE);
      const page = Math.floor(state.candidateIndex / CANDIDATE_PAGE_SIZE) + 1;
      const pager = document.createElement('li');
      pager.className = 'pager';
      pager.textContent = `上一頁  ${page}/${pages}  下一頁`;
      pager.addEventListener('mousedown', (event) => {
        event.preventDefault();
        const rect = pager.getBoundingClientRect();
        composer.moveCandidatePage(event.clientX < rect.left + rect.width / 2 ? -1 : 1);
        apply(composer.getState());
      });
      candidatesEl.append(pager);
    }
  }
  if (state.commit) {
    const start = editor.selectionStart;
    const end = editor.selectionEnd;
    editor.value = `${editor.value.slice(0, start)}${state.commit}${editor.value.slice(end)}`;
    const caret = start + state.commit.length;
    editor.selectionStart = caret;
    editor.selectionEnd = caret;
  }
}

function apply(state: ComposerState): void {
  render(state);
}

function insertPickedSymbol(symbol: string): void {
  apply(composer.insertSymbol(symbol));
  if (symbolTableOpen && symbolPad.dataset.table !== 'win11') symbolPad.hidden = true;
  symbolTableOpen = !symbolPad.hidden;
  editor.focus();
}

function renderSymbolPad(): void {
  symbolPad.hidden = false;
  symbolPad.replaceChildren();
  symbolPad.dataset.table = symbolTableKind;
  const title = document.createElement('h2');
  const switcher = document.createElement('div');
  switcher.className = 'symbol-switch';
  for (const kind of ['win10', 'win11'] as const) {
    const button = document.createElement('button');
    button.type = 'button';
    button.textContent = kind === 'win10' ? 'Windows 10 小鍵盤' : 'Windows 11 符號表';
    button.classList.toggle('active', symbolTableKind === kind);
    button.addEventListener('mousedown', (event) => {
      event.preventDefault();
      symbolTableKind = kind;
      renderSymbolPad();
    });
    switcher.append(button);
  }
  if (symbolTableKind === 'win11') {
    title.textContent = '致敬Windows標點符號表';
    const grid = document.createElement('div');
    grid.className = 'symbol-grid';
    for (const row of WIN11_ROWS) {
      for (const symbol of row) {
        const button = document.createElement('button');
        button.type = 'button';
        button.textContent = symbol;
        button.addEventListener('mousedown', (event) => {
          event.preventDefault();
          insertPickedSymbol(symbol);
        });
        grid.append(button);
      }
    }
    symbolPad.append(title, switcher, grid);
    symbolTableOpen = true;
    return;
  }
  title.textContent = '致敬windows標點符號小鍵盤';
  const keys = document.createElement('div');
  keys.className = 'symbol-keys';
  for (const [key, symbol] of Object.entries(WIN10_SYMBOLS)) {
    const button = document.createElement('button');
    button.type = 'button';
    const cap = document.createElement('span');
    cap.className = 'symbol-cap';
    cap.textContent = key;
    const mark = document.createElement('span');
    mark.textContent = symbol;
    button.append(cap, mark);
    button.addEventListener('mousedown', (event) => {
      event.preventDefault();
      insertPickedSymbol(symbol);
      symbolPad.hidden = true;
      symbolTableOpen = false;
    });
    keys.append(button);
  }
  symbolPad.append(title, switcher, keys);
  symbolTableOpen = true;
}

function onKey(event: KeyboardEvent, up = false): void {
  if (swallowPadKey && event.code === swallowPadKey) {
    event.preventDefault();
    if (up) swallowPadKey = '';
    return;
  }
  if (!up && event.ctrlKey && event.altKey && event.key === ',') {
    event.preventDefault();
    if (symbolTableOpen) {
      symbolPad.hidden = true;
      symbolTableOpen = false;
    } else {
      renderSymbolPad();
    }
    return;
  }
  if (symbolTableOpen && !up) {
    if (event.key === 'Escape') {
      event.preventDefault();
      symbolPad.hidden = true;
      symbolTableOpen = false;
      return;
    }
    if (symbolTableKind === 'win10') {
      const padKey = WIN10_CODE_KEYS[event.code] ?? (event.key.length === 1 ? event.key.toLowerCase() : event.key);
      const symbol = WIN10_SYMBOLS[padKey];
      if (symbol && !event.ctrlKey && !event.altKey) {
        event.preventDefault();
        swallowPadKey = event.code;
        insertPickedSymbol(symbol);
        symbolPad.hidden = true;
        symbolTableOpen = false;
        return;
      }
    }
  }
  if (event.metaKey || event.altKey) return;
  if (event.isComposing) return;
  const payload = {
    key: event.key,
    shift: event.shiftKey,
    ctrl: event.ctrlKey,
    alt: event.altKey,
    meta: event.metaKey,
    literal: event.code.startsWith('Numpad'),
  };
  const state = up ? composer.handleKeyUp(payload) : composer.handleKey(payload);
  const pasteChord =
    state.composing &&
    ((event.ctrlKey && !event.shiftKey && !event.altKey && !event.metaKey && event.key.toLowerCase() === 'v') ||
      (event.shiftKey && !event.ctrlKey && !event.altKey && !event.metaKey && event.key === 'Insert'));
  const swallow =
    event.key === 'Shift' ||
    state.composing ||
    Boolean(state.commit) ||
    (event.ctrlKey && !pasteChord) ||
    ['Backspace', 'Enter', 'Escape', ' ', 'ArrowDown', 'ArrowUp', 'ArrowLeft', 'ArrowRight', 'PageDown', 'PageUp', 'Home', 'End'].includes(event.key);
  if (!up && swallow && event.key !== 'Tab') event.preventDefault();
  apply(state);
}

editor.addEventListener('keydown', (event) => onKey(event));
editor.addEventListener('keyup', (event) => onKey(event, true));
editor.addEventListener('paste', (event) => {
  if (!composer.getState().composing) return;
  const text = event.clipboardData?.getData('text/plain') ?? '';
  if (!text) return;
  event.preventDefault();
  apply(composer.insertPaste(text));
});
editor.focus();
render(composer.getState());

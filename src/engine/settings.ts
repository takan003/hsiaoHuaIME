import type { LayoutId } from './types.js';

export type AssociationMode = 'off' | 'forward' | 'backward' | 'forward-then-backward' | 'backward-then-forward';

export interface ImeHotkeys {
  toggleMode: string;
  openCandidates: string;
  punctuationMenu: string;
  restoreZhuyin: string;
  restoreAllZhuyin: string;
  fullWidth: string;
}

export interface SymbolHotkey {
  chord: string;
  symbol: string;
}

export interface ImeSettings {
  layout: LayoutId;
  emoji: boolean;
  rareChars: boolean;
  candidateHabit: boolean;
  association: AssociationMode;
  associationHabit: boolean;
  customHabit: boolean;
  phraseCandidates: boolean;
  associationMenu: boolean;
  inputFont: string;
  mcbWeight: number;
  mineWeight: number;
  hotkeys: ImeHotkeys;
  symbolHotkeys: SymbolHotkey[];
}

export interface CustomPhrase {
  text: string;
  reading: string;
}

export interface UserHabits {
  chars: Record<string, Record<string, number>>;
  phrases: Record<string, number>;
  custom: Record<string, number>;
}

export const DEFAULT_HOTKEYS: ImeHotkeys = {
  toggleMode: 'Shift',
  openCandidates: 'ArrowDown',
  punctuationMenu: '`',
  restoreZhuyin: 'Ctrl+Backspace',
  restoreAllZhuyin: 'Ctrl+ArrowDown',
  fullWidth: 'Shift+Space',
};

export const DEFAULT_SYMBOL_HOTKEYS: SymbolHotkey[] = [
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

const LEGACY_SYMBOL_KEYS = ['comma', 'period', 'enumeration', 'semicolon', 'question', 'colon', 'exclaim', 'quoteOpen', 'quoteClose'] as const;

export const DEFAULT_SETTINGS: ImeSettings = {
  layout: 'daqian',
  emoji: true,
  rareChars: true,
  candidateHabit: false,
  association: 'forward',
  associationHabit: false,
  customHabit: false,
  phraseCandidates: true,
  associationMenu: true,
  inputFont: 'Microsoft JhengHei UI',
  mcbWeight: 40,
  mineWeight: 60,
  hotkeys: { ...DEFAULT_HOTKEYS },
  symbolHotkeys: DEFAULT_SYMBOL_HOTKEYS.map((item) => ({ ...item })),
};

export function normalizeHotkeys(value: Partial<ImeHotkeys> | undefined): ImeHotkeys {
  const next = { ...DEFAULT_HOTKEYS };
  if (!value) return next;
  for (const key of Object.keys(DEFAULT_HOTKEYS) as (keyof ImeHotkeys)[]) {
    const chord = value[key];
    if (typeof chord === 'string' && chord.trim()) next[key] = normalizeChord(chord.trim());
  }
  return next;
}

const SHIFTED_KEYS: Record<string, string> = {
  '!': '1', '@': '2', '#': '3', $: '4', '%': '5', '^': '6', '&': '7', '*': '8', '(': '9', ')': '0',
  _: '-', '+': '=', '{': '[', '}': ']', '|': '\\', ':': ';', '"': "'", '<': ',', '>': '.', '?': '/', '~': '`',
};

export function normalizeChord(chord: string): string {
  const parts = chord.split('+').filter(Boolean);
  if (!parts.length) return chord;
  let key = parts.pop() ?? '';
  if (key.length === 1) key = key.toLowerCase();
  if (parts.includes('Shift')) key = SHIFTED_KEYS[key] ?? key;
  return [...parts, key].join('+');
}

export function chordOf(event: { key: string; shift?: boolean; ctrl?: boolean; alt?: boolean }): string {
  const parts: string[] = [];
  if (event.ctrl) parts.push('Ctrl');
  if (event.shift) parts.push('Shift');
  if (event.alt) parts.push('Alt');
  let key = event.key === ' ' ? 'Space' : event.key;
  if (key.length === 1) key = key.toLowerCase();
  parts.push(key);
  return normalizeChord(parts.join('+'));
}

export function normalizeSymbolHotkeys(value: unknown, legacy?: Record<string, unknown>): SymbolHotkey[] {
  if (Array.isArray(value)) {
    const next: SymbolHotkey[] = [];
    const seen = new Set<string>();
    for (const item of value) {
      if (!item || typeof item !== 'object') continue;
      const record = item as { chord?: unknown; symbol?: unknown };
      const chord = typeof record.chord === 'string' ? normalizeChord(record.chord.trim()) : '';
      const symbol = typeof record.symbol === 'string' ? [...record.symbol.trim()].slice(0, 8).join('') : '';
      if (!chord || !symbol || symbol.includes('"') || symbol.includes('\\') || seen.has(chord)) continue;
      seen.add(chord);
      next.push({ chord, symbol });
    }
    return next;
  }
  const next = DEFAULT_SYMBOL_HOTKEYS.map((item) => ({ ...item }));
  if (!legacy) return next;
  LEGACY_SYMBOL_KEYS.forEach((key, index) => {
    const chord = legacy[key];
    if (typeof chord === 'string' && chord.trim()) next[index].chord = normalizeChord(chord.trim());
  });
  return next;
}

export function punctuationForChord(symbolHotkeys: SymbolHotkey[], chord: string): string | null {
  const match = symbolHotkeys.find((item) => normalizeChord(item.chord) === chord);
  return match ? match.symbol : null;
}

export function toFullWidth(text: string, enabled: boolean): string {
  if (!enabled) return text;
  return [...text]
    .map((character) => {
      const code = character.codePointAt(0) ?? 0;
      if (code === 0x20) return '\u3000';
      if (code >= 0x21 && code <= 0x7e) return String.fromCodePoint(code + 0xfee0);
      return character;
    })
    .join('');
}

export function clampWeight(value: unknown, fallback: number): number {
  const number = Number(value);
  if (!Number.isFinite(number)) return fallback;
  return Math.max(0, Math.min(100, Math.round(number)));
}

export function emptyHabits(): UserHabits {
  return { chars: {}, phrases: {}, custom: {} };
}

const EMOJI = /[\u{1F000}-\u{1FAFF}\u{2600}-\u{27BF}\u{2300}-\u{23FF}\u200D\uFE0F\u20E3]/u;

export function hasEmoji(text: string): boolean {
  return EMOJI.test(text);
}

export function isRareText(text: string, big5: Set<string>): boolean {
  for (const character of text) {
    const code = character.codePointAt(0) ?? 0;
    const han =
      (code >= 0x3400 && code <= 0x4dbf) ||
      (code >= 0x4e00 && code <= 0x9fff) ||
      (code >= 0xf900 && code <= 0xfaff) ||
      (code >= 0x20000 && code <= 0x2fa1f) ||
      (code >= 0x30000 && code <= 0x3347f);
    if (han && !big5.has(character)) return true;
  }
  return false;
}

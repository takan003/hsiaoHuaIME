import type { LayoutId } from './types.js';

export interface SyllableHint {
  initial: string;
  medial: string;
  final: string;
  tone: string;
}

const DAQIAN: Record<string, string> = {
  '1': 'ㄅ', '2': 'ㄉ', '3': 'ˇ', '4': 'ˋ', '5': 'ㄓ', '6': 'ˊ', '7': '˙',
  '8': 'ㄚ', '9': 'ㄞ', '0': 'ㄢ', '-': 'ㄦ', q: 'ㄆ', w: 'ㄊ', e: 'ㄍ',
  r: 'ㄐ', t: 'ㄔ', y: 'ㄗ', u: 'ㄧ', i: 'ㄛ', o: 'ㄟ', p: 'ㄣ',
  a: 'ㄇ', s: 'ㄋ', d: 'ㄎ', f: 'ㄑ', g: 'ㄕ', h: 'ㄘ', j: 'ㄨ',
  k: 'ㄜ', l: 'ㄠ', ';': 'ㄤ', z: 'ㄈ', x: 'ㄌ', c: 'ㄏ', v: 'ㄒ',
  b: 'ㄖ', n: 'ㄙ', m: 'ㄩ', ',': 'ㄝ', '.': 'ㄡ', '/': 'ㄥ',
};

const ETEN: Record<string, string> = {
  b: 'ㄅ', p: 'ㄆ', m: 'ㄇ', f: 'ㄈ', d: 'ㄉ', t: 'ㄊ', n: 'ㄋ', l: 'ㄌ',
  v: 'ㄍ', k: 'ㄎ', h: 'ㄏ', g: 'ㄐ', '7': 'ㄑ', c: 'ㄒ', ',': 'ㄓ', '.': 'ㄔ',
  '/': 'ㄕ', j: 'ㄖ', ';': 'ㄗ', "'": 'ㄘ', s: 'ㄙ', e: 'ㄧ', x: 'ㄨ', u: 'ㄩ',
  a: 'ㄚ', o: 'ㄛ', r: 'ㄜ', w: 'ㄝ', i: 'ㄞ', q: 'ㄟ', z: 'ㄠ', y: 'ㄡ',
  '8': 'ㄢ', '9': 'ㄣ', '0': 'ㄤ', '-': 'ㄥ', '=': 'ㄦ',
  ' ': 'ˉ', '2': 'ˊ', '3': 'ˇ', '4': 'ˋ', '1': '˙',
};

const JINGYE: Record<string, string> = {
  '2': 'ㄅ', w: 'ㄆ', s: 'ㄇ', x: 'ㄈ', '3': 'ㄉ', e: 'ㄊ', d: 'ㄋ', c: 'ㄌ',
  r: 'ㄍ', f: 'ㄎ', v: 'ㄏ', t: 'ㄐ', g: 'ㄑ', b: 'ㄒ', '6': 'ㄓ', y: 'ㄔ',
  h: 'ㄕ', n: 'ㄖ', u: 'ㄗ', j: 'ㄘ', m: 'ㄙ', '-': 'ㄧ', '[': 'ㄨ', "'": 'ㄩ',
  '8': 'ㄚ', i: 'ㄛ', k: 'ㄜ', ',': 'ㄝ', '9': 'ㄞ', o: 'ㄟ', l: 'ㄠ', '.': 'ㄡ',
  '0': 'ㄢ', p: 'ㄣ', ';': 'ㄤ', '/': 'ㄥ', '=': 'ㄦ',
  ' ': 'ˉ', q: 'ˊ', a: 'ˇ', z: 'ˋ', '1': '˙',
};

const HSU_START: Record<string, string> = {
  b: 'ㄅ', p: 'ㄆ', m: 'ㄇ', f: 'ㄈ', d: 'ㄉ', t: 'ㄊ', n: 'ㄋ', l: 'ㄌ',
  g: 'ㄍ', k: 'ㄎ', h: 'ㄏ', j: 'ㄓ', v: 'ㄔ', c: 'ㄕ', r: 'ㄖ', z: 'ㄗ',
  a: 'ㄘ', s: 'ㄙ', e: 'ㄧ', x: 'ㄨ', u: 'ㄩ', y: 'ㄚ', i: 'ㄞ', w: 'ㄠ', o: 'ㄡ',
};

const HSU_LATER: Record<string, string> = {
  e: 'ㄧ',
  x: 'ㄨ',
  u: 'ㄩ',
  y: 'ㄚ',
  h: 'ㄛ',
  g: 'ㄜ',
  i: 'ㄞ',
  a: 'ㄟ',
  w: 'ㄠ',
  o: 'ㄡ',
  m: 'ㄢ',
  n: 'ㄣ',
  k: 'ㄤ',
  l: 'ㄥ',
};

const HSU_TONE: Record<string, string> = { d: 'ˊ', f: 'ˇ', j: 'ˋ', s: '˙', ' ': 'ˉ' };

export const CTRL_PUNCTUATION: Record<string, string> = {
  ',': '，',
  '.': '。',
  "'": '、',
  ';': '；',
  '/': '？',
  l: '：',
  '1': '！',
  '[': '「',
  ']': '」',
};

export const PUNCTUATION_PAGE = ['，', '。', '、', '；', '：', '？', '！', '「', '」', '『', '』', '（', '）', '…', '—', '·'];

function hsuSymbol(key: string, syllable?: SyllableHint): string | null {
  const started = Boolean(syllable && (syllable.initial || syllable.medial || syllable.final));
  if (started && !syllable?.tone && HSU_TONE[key]) return HSU_TONE[key] ?? null;
  if (!started) return HSU_START[key] ?? null;
  if (key === 'e' && syllable?.medial) return 'ㄝ';
  if (syllable?.medial || syllable?.final) return null;
  return HSU_LATER[key] ?? (key === 'e' ? 'ㄧ' : null);
}

export function mapKey(layout: LayoutId, key: string, syllable?: SyllableHint): string | null {
  if (key.length !== 1) return null;
  const normalized = key.toLowerCase();
  if (layout === 'eten') return ETEN[normalized] ?? null;
  if (layout === 'jingye') return JINGYE[normalized] ?? null;
  if (layout === 'hsu') return hsuSymbol(normalized, syllable);
  return DAQIAN[normalized] ?? null;
}

export function rewriteHsu(syllable: SyllableHint): void {
  if ((syllable.initial === 'ㄓ' || syllable.initial === 'ㄍ') && (syllable.medial === 'ㄧ' || syllable.medial === 'ㄩ')) {
    syllable.initial = 'ㄐ';
  } else if (syllable.initial === 'ㄔ' && (syllable.medial === 'ㄧ' || syllable.medial === 'ㄩ')) {
    syllable.initial = 'ㄑ';
  } else if (syllable.initial === 'ㄕ' && (syllable.medial === 'ㄧ' || syllable.medial === 'ㄩ')) {
    syllable.initial = 'ㄒ';
  }
  if (!syllable.tone || syllable.medial || syllable.final) return;
  const standalone: Record<string, string> = { ㄍ: 'ㄜ', ㄏ: 'ㄛ', ㄇ: 'ㄢ', ㄋ: 'ㄣ', ㄎ: 'ㄤ', ㄌ: 'ㄦ' };
  const next = standalone[syllable.initial];
  if (!next) return;
  syllable.initial = '';
  syllable.final = next;
}

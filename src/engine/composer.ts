import { Dictionary } from './dictionary.js';
import { displayReading, hasTone, isBopomofo, isTone, stripTone, SyllableBuilder } from './bopomofo.js';
import { mapKey, PUNCTUATION_PAGE, rewriteHsu } from './layout.js';
import {
  DEFAULT_SETTINGS,
  chordOf,
  emptyHabits,
  normalizeHotkeys,
  normalizeSymbolHotkeys,
  punctuationForChord,
  toFullWidth,
  type CustomPhrase,
  type ImeSettings,
  type UserHabits,
} from './settings.js';
import type { Candidate, ComposerState, InputMode, KeyEventLike, LayoutId } from './types.js';

export const CANDIDATE_PAGE_SIZE = 10;

const NUMERALS = new Set('０１２３４５６７８９零〇一二三四五六七八九十百千萬億兩壹貳參肆伍陸柒捌玖拾佰仟'.split(''));

function isNumeralChar(character: string): boolean {
  return /^[0-9]$/.test(character) || NUMERALS.has(character);
}

function startsWithNumeral(text: string): boolean {
  const first = [...text][0] ?? '';
  return isNumeralChar(first);
}

// Common measure words / units that follow Arabic or Chinese numerals.
// A matching unit gets priority when the previous character is a numeral.
const PREFERRED_UNITS: Record<string, string[]> = {
  'ㄍㄜˋ': ['個'],
  'ㄍㄜ˙': ['個'],
  'ㄒㄧㄤˋ': ['項'],
  'ㄊㄧㄠˊ': ['條'],
  'ㄓㄨㄥˇ': ['種'],
  'ㄨㄟˋ': ['位'],
  'ㄇㄧㄥˊ': ['名'],
  'ㄐㄧㄢˋ': ['件'],
  'ㄈㄣˋ': ['份'],
  'ㄘˋ': ['次'],
  'ㄏㄨㄟˊ': ['回'],
  'ㄅㄧㄢˋ': ['遍'],
  'ㄙㄨㄟˋ': ['歲'],
  'ㄋㄧㄢˊ': ['年'],
  'ㄩㄝˋ': ['月'],
  'ㄖˋ': ['日'],
  'ㄓㄡ': ['週', '周'],
  'ㄈㄣ': ['分'],
  'ㄇㄧㄠˇ': ['秒'],
  'ㄩㄢˊ': ['元', '員', '圓'],
  'ㄎㄨㄞˋ': ['塊'],
  'ㄐㄧㄠˇ': ['角', '腳'],
  'ㄎㄜˋ': ['克', '課', '刻'],
  'ㄐㄧㄣ': ['斤'],
  'ㄔˇ': ['尺'],
  'ㄌㄧˇ': ['里'],
  'ㄕㄥ': ['升', '聲'],
  'ㄉㄨˋ': ['度'],
  'ㄧㄝˋ': ['頁', '夜', '葉'],
  'ㄓㄤ': ['張', '章'],
  'ㄓ': ['支', '隻', '枝'],
  'ㄊㄞˊ': ['台', '臺'],
  'ㄌㄧㄤˋ': ['輛'],
  'ㄐㄧㄚˋ': ['架'],
  'ㄊㄡˊ': ['頭'],
  'ㄆㄧˇ': ['匹'],
  'ㄕㄨㄤ': ['雙'],
  'ㄉㄨㄟˋ': ['對', '隊'],
  'ㄗㄨˇ': ['組'],
  'ㄆㄧ': ['批'],
  'ㄒㄧㄤ': ['箱', '鄉'],
  'ㄏㄜˊ': ['盒'],
  'ㄅㄠ': ['包'],
  'ㄉㄞˋ': ['袋'],
  'ㄆㄧㄥˊ': ['瓶'],
  'ㄅㄟ': ['杯'],
  'ㄨㄢˇ': ['碗', '晚'],
  'ㄆㄢˊ': ['盤'],
  'ㄘㄢ': ['餐'],
  'ㄉㄠˋ': ['道'],
  'ㄊㄧˊ': ['題'],
  'ㄐㄧㄝˊ': ['節'],
  'ㄉㄨㄢˋ': ['段'],
  'ㄐㄩˋ': ['句'],
  'ㄗˋ': ['字'],
  'ㄏㄤˊ': ['行'],
  'ㄌㄧㄝˋ': ['列'],
  'ㄆㄞˊ': ['排'],
  'ㄏㄠˋ': ['號'],
  'ㄌㄡˊ': ['樓'],
  'ㄘㄥˊ': ['層'],
  'ㄐㄧㄢ': ['間'],
  'ㄏㄨˋ': ['戶'],
  'ㄐㄧㄚ': ['家'],
  'ㄙㄨㄛˇ': ['所'],
  'ㄙㄠ': ['艘'],
  'ㄅㄢ': ['班'],
  'ㄔㄤˇ': ['場', '廠'],
  'ㄐㄩˊ': ['局'],
  'ㄌㄨㄣˊ': ['輪'],
  'ㄆㄞ': ['拍'],
  'ㄈㄚ': ['發'],
  'ㄇㄟˊ': ['枚'],
  'ㄎㄜ': ['顆', '棵', '科'],
  'ㄌㄧˋ': ['粒', '例'],
  'ㄆㄧㄢˋ': ['片'],
  'ㄍㄣ': ['根'],
  'ㄅㄚˇ': ['把'],
  'ㄇㄧㄢˋ': ['面'],
  'ㄕㄢˋ': ['扇'],
  'ㄈㄨˊ': ['幅'],
  'ㄈㄨˋ': ['副'],
  'ㄊㄠˋ': ['套'],
  'ㄑㄩㄣˊ': ['群'],
  'ㄉㄨㄟ': ['堆'],
  'ㄔㄨㄢˋ': ['串'],
  'ㄕㄨˋ': ['束'],
  'ㄐㄩㄢˇ': ['捲'],
  'ㄎㄨㄣˇ': ['捆'],
  'ㄓㄣˋ': ['陣', '鎮'],
  'ㄈㄢ': ['番'],
  'ㄊㄤˋ': ['趟'],
  'ㄗㄠ': ['遭'],
  'ㄒㄧㄚˋ': ['下'],
  'ㄑㄩㄢˊ': ['拳'],
  'ㄉㄠ': ['刀'],
  'ㄓㄣ': ['針'],
  'ㄒㄧㄢˋ': ['線', '縣'],
  'ㄉㄧ': ['滴'],
  'ㄎㄡˇ': ['口'],
  'ㄖㄣˊ': ['人'],
  'ㄌㄧㄢˊ': ['連'],
  'ㄧㄥˊ': ['營'],
  'ㄕ': ['師'],
  'ㄌㄩˇ': ['旅'],
  'ㄊㄨㄢˊ': ['團'],
  'ㄐㄩㄣ': ['軍'],
  'ㄕㄥˇ': ['省'],
  'ㄕˋ': ['市', '式', '室'],
  'ㄑㄩ': ['區'],
  'ㄘㄨㄣ': ['村'],
  'ㄌㄧㄣˊ': ['鄰'],
  'ㄍㄨㄢˇ': ['館'],
  'ㄉㄧㄢˋ': ['店'],
  'ㄒㄧㄠˋ': ['校'],
  'ㄒㄧˋ': ['系'],
  'ㄐㄧㄝˋ': ['屆'],
  'ㄑㄧˊ': ['期'],
  'ㄖㄣˋ': ['任'],
  'ㄉㄧㄢˇ': ['點'],
  'ㄐㄧˊ': ['級'],
  'ㄉㄥˇ': ['等'],
  'ㄌㄟˋ': ['類'],
  'ㄎㄨㄢˇ': ['款'],
  'ㄒㄧㄥˊ': ['型'],
  'ㄧㄤˋ': ['樣'],
  'ㄇㄨˋ': ['目'],
  'ㄗㄜˊ': ['則'],
  'ㄢˋ': ['案'],
  'ㄨㄣˋ': ['問'],
  'ㄇㄚˇ': ['碼'],
  'ㄆㄧㄢ': ['篇'],
  'ㄌㄢˊ': ['欄'],
  'ㄍㄜˊ': ['格'],
};

const PREFERRED_UNIT_BASES: Record<string, string[]> = {};
for (const [reading, chars] of Object.entries(PREFERRED_UNITS)) {
  const base = stripTone(reading);
  const bucket = PREFERRED_UNIT_BASES[base] ?? (PREFERRED_UNIT_BASES[base] = []);
  for (const character of chars) {
    if (!bucket.includes(character)) bucket.push(character);
  }
}

function preferredUnitChars(reading: string, loose = false): string[] {
  if (!reading) return [];
  const exact = PREFERRED_UNITS[reading];
  if (exact) return exact;
  if (!loose && hasTone(reading)) return [];
  return PREFERRED_UNIT_BASES[stripTone(reading)] ?? [];
}

const DATE_UNIT_CHARS: Record<string, string> = {
  'ㄋㄧㄢˊ': '年',
  'ㄩㄝˋ': '月',
  'ㄖˋ': '日',
  'ㄈㄣ': '分',
  'ㄇㄧㄠˇ': '秒',
  'ㄓˋ': '至',
  'ㄉㄧㄢˇ': '點',
  'ㄏㄠˋ': '號',
  'ㄎㄜˋ': '刻',
};

const DATE_NUMERAL_CHARS: Record<string, string> = {
  'ㄧ': '一',
  'ㄦˋ': '二',
  'ㄙㄢ': '三',
  'ㄙˋ': '四',
  'ㄨˇ': '五',
  'ㄌㄧㄡˋ': '六',
  'ㄑㄧ': '七',
  'ㄅㄚ': '八',
  'ㄐㄧㄡˇ': '九',
  'ㄅㄞˇ': '百',
  'ㄑㄧㄢ': '千',
  'ㄨㄢˋ': '萬',
  'ㄧˋ': '億',
  'ㄌㄧㄥˊ': '〇',
  'ㄌㄧㄤˇ': '兩',
};

const DATE_DIGITS = '0123456789０１２３４５６７８９';

const ADVERB_END_CHARS = new Set([...'極快慢力聲靜細楚單然斷續烈情柔敢利功實慎禮貌嚴肅認心興奮動苦']);
const VERB_START_CHARS = new Set(
  [...'除做做工學看說聽讀寫走跑跳吃喝玩買賣用拿放打拉推開關進出上下起坐站想思考感覺愛恨問答回覆處理改善解決協助幫助支持配合參與進行推動發展建設創造研究討論說明表示表達分享提供使用操作控制管理經營服務照顧保護維護修理製造生產加工完成執行實現達到獲得取得增加減少改變調整設定開啟關閉儲存刪除確認檢查測試驗證分析評估比較選擇決定判斷繼續繼'],
);

function isReadingText(text: string): boolean {
  const chars = [...text];
  return chars.length > 0 && chars.every((character) => isBopomofo(character));
}

function builderFromReading(reading: string): SyllableBuilder {
  const builder = new SyllableBuilder();
  for (const symbol of reading) {
    if (isBopomofo(symbol)) builder.accept(symbol);
  }
  return builder;
}

interface Slot {
  builder: SyllableBuilder;
  text: string;
  locked: boolean;
  loose: boolean;
  literal: boolean;
  fromPhrase: boolean;
}

export class Composer {
  private dict: Dictionary;
  private mode: InputMode = 'zh';
  private layout: LayoutId = 'daqian';
  private settings: ImeSettings = { ...DEFAULT_SETTINGS };
  private habits: UserHabits = emptyHabits();
  private slots: Slot[] = [];
  private current = new SyllableBuilder();
  private cursor = 0;
  private caret = 0;
  private candidates: Candidate[] = [];
  private candidateIndex = 0;
  private candidatesOpen = false;
  private punctuationOpen = false;
  private associationOpen = false;
  private associationSeed = '';
  private lastCommit = '';
  private committedTail = '';
  private shiftArmed = false;
  private shiftHeld = false;
  private ctrlArmed = false;
  private ctrlHeld = false;
  private fullWidth = false;

  constructor(dict: Dictionary) {
    this.dict = dict;
    this.dict.configure(this.settings, this.habits, []);
  }

  configure(settings: ImeSettings, habits: UserHabits, custom: CustomPhrase[]): void {
    this.settings = {
      ...DEFAULT_SETTINGS,
      ...settings,
      inputFont: settings.inputFont || DEFAULT_SETTINGS.inputFont,
      hotkeys: normalizeHotkeys(settings.hotkeys),
      symbolHotkeys: normalizeSymbolHotkeys(settings.symbolHotkeys, settings.hotkeys as unknown as Record<string, unknown>),
    };
    this.habits = habits;
    this.layout = settings.layout;
    this.dict.configure(this.settings, habits, custom);
  }

  getState(): ComposerState {
    const converted = this.slots.map((slot) => slot.text).join('');
    const preedit = this.current.empty ? '' : displayReading(this.current.reading);
    const before = this.slots.slice(0, this.caret).map((slot) => slot.text).join('');
    const after = this.slots.slice(this.caret).map((slot) => slot.text).join('');
    const targetIndex = this.targetIndex();
    let targetOffset = 0;
    for (let i = 0; i < targetIndex; i += 1) targetOffset += [...(this.slots[i]?.text ?? '')].length;
    if (this.caret <= targetIndex) targetOffset += [...preedit].length;
    return {
      mode: this.mode,
      layout: this.layout,
      composing: this.slots.length > 0 || !this.current.empty || this.punctuationOpen,
      preedit,
      converted,
      composition: `${before}${preedit}${after}`,
      syllables: this.slots.map((slot) => ({
        reading: slot.builder.reading,
        text: slot.text,
        locked: slot.locked,
      })),
      cursor: this.cursor,
      caret: [...before].length + [...preedit].length,
      targetIndex,
      targetOffset,
      targetText: this.slots[targetIndex]?.text ?? '',
      candidates: this.candidates,
      candidateIndex: this.candidateIndex,
      candidatesOpen: this.candidatesOpen || this.punctuationOpen,
      associationOpen: this.associationOpen,
      commit: this.lastCommit,
      fullWidth: this.fullWidth,
    };
  }

  handleKeyUp(event: KeyEventLike): ComposerState {
    this.lastCommit = '';
    if (event.key === 'Shift') {
      const tapped = this.shiftArmed;
      this.shiftArmed = false;
      this.shiftHeld = false;
      if (tapped && normalizeHotkeys(this.settings.hotkeys).toggleMode === 'Shift') this.toggleMode();
    }
    if (event.key === 'Control') {
      this.ctrlArmed = false;
      this.ctrlHeld = false;
    }
    return this.getState();
  }

  handleKey(event: KeyEventLike): ComposerState {
    this.lastCommit = '';
    const key = event.key;
    const shift = Boolean(event.shift);
    const ctrl = Boolean(event.ctrl);
    const alt = Boolean(event.alt);
    const meta = Boolean(event.meta);

    if (key === 'Shift') {
      if (!this.shiftHeld) {
        this.shiftHeld = true;
        this.shiftArmed = true;
      }
      return this.getState();
    }
    this.shiftArmed = false;

    if (key === 'Control') {
      if (!this.ctrlHeld) {
        this.ctrlHeld = true;
        this.ctrlArmed = true;
      }
      return this.getState();
    }
    this.ctrlArmed = false;

    if (meta || alt) return this.getState();

    const hotkeys = normalizeHotkeys(this.settings.hotkeys);
    const chord = chordOf(event);
    if (hotkeys.fullWidth === chord) {
      this.fullWidth = !this.fullWidth;
      return this.getState();
    }
    if (hotkeys.toggleMode !== 'Shift' && hotkeys.toggleMode === chord) {
      this.toggleMode();
      return this.getState();
    }
    if (hotkeys.restoreZhuyin === chord) {
      if (this.isComposing()) this.backspace(true);
      return this.getState();
    }
    if (hotkeys.restoreAllZhuyin === chord) {
      if (this.isComposing()) this.restoreAllReadings();
      return this.getState();
    }
    const punct = punctuationForChord(this.settings.symbolHotkeys ?? [], chord);
    if (punct) {
      this.insertOrCommit(punct);
      return this.getState();
    }
    if (ctrl) return this.getState();

    if (this.mode === 'en') {
      if (!this.isComposing()) {
        if (key.length === 1) this.commitText(key);
        return this.getState();
      }
      if (this.punctuationOpen || this.candidatesOpen) {
        const consumed = this.handleCandidateKeys(key);
        if (consumed) return this.getState();
      }
      if (key === 'Escape') {
        this.resetComposition();
        return this.getState();
      }
      if (key === 'Backspace') {
        this.backspace(false);
        return this.getState();
      }
      if (key === 'Delete') {
        this.deleteForward();
        return this.getState();
      }
      if (key === 'Enter') {
        this.commitComposition(true);
        return this.getState();
      }
      if (chord === hotkeys.openCandidates || key === 'PageDown') {
        this.openCandidates();
        return this.getState();
      }
      if (key === 'ArrowUp' || key === 'PageUp') {
        if (this.candidatesOpen) this.moveCandidate(-1);
        else if (key === 'ArrowUp') this.openAssociations();
        return this.getState();
      }
      if (key === 'ArrowLeft') {
        this.moveCursor(-1);
        return this.getState();
      }
      if (key === 'ArrowRight') {
        this.moveCursor(1);
        return this.getState();
      }
      if (key === 'Home') {
        this.moveCursorTo(0);
        return this.getState();
      }
      if (key === 'End') {
        this.moveCursorTo(this.slots.length);
        return this.getState();
      }
      if (key.length === 1) this.insertLiteral(key);
      return this.getState();
    }

    if (shift && key.length === 1 && /[A-Za-z]/.test(key)) {
      this.insertOrCommit(key);
      return this.getState();
    }

    if (this.punctuationOpen || this.candidatesOpen) {
      const consumed = this.handleCandidateKeys(key);
      if (consumed) return this.getState();
    }

    if (key === 'Escape') {
      this.resetComposition();
      return this.getState();
    }
    if (key === 'Backspace') {
      this.backspace(false);
      return this.getState();
    }
    if (key === 'Delete') {
      this.deleteForward();
      return this.getState();
    }
    if (key === 'Enter') {
      this.commitComposition(true);
      return this.getState();
    }
    if (key === ' ') {
      this.handleSpace();
      return this.getState();
    }
    if (chord === hotkeys.openCandidates || key === 'PageDown') {
      this.openCandidates();
      return this.getState();
    }
    if (key === 'ArrowUp' || key === 'PageUp') {
      if (this.candidatesOpen) this.moveCandidate(-1);
      else if (key === 'ArrowUp') this.openAssociations();
      return this.getState();
    }
    if (key === 'ArrowLeft') {
      this.moveCursor(-1);
      return this.getState();
    }
    if (key === 'ArrowRight') {
      this.moveCursor(1);
      return this.getState();
    }
    if (key === 'Home') {
      this.moveCursorTo(0);
      return this.getState();
    }
    if (key === 'End') {
      this.moveCursorTo(this.slots.length);
      return this.getState();
    }
    if (chord === hotkeys.punctuationMenu) {
      this.openPunctuation();
      return this.getState();
    }
    if (this.candidatesOpen && /^[1-9]$/.test(key)) {
      this.chooseCandidate(this.candidatePageStart() + Number(key) - 1);
      return this.getState();
    }

    const mapped = event.literal ? null : mapKey(this.layout, key, this.current);
    if (mapped && isBopomofo(mapped)) {
      if (isTone(mapped) && mapped !== 'ˉ' && this.current.empty) this.insertOrCommit(mapped);
      else this.inputSymbol(mapped);
      return this.getState();
    }

    if (key.length === 1) this.insertOrCommit(key);
    return this.getState();
  }

  moveCandidatePage(delta: number): void {
    if (!this.candidates.length || delta === 0) return;
    const pages = Math.ceil(this.candidates.length / CANDIDATE_PAGE_SIZE);
    if (pages <= 1) return;
    const page = Math.floor(this.candidateIndex / CANDIDATE_PAGE_SIZE);
    const offset = this.candidateIndex % CANDIDATE_PAGE_SIZE;
    const nextPage = (page + delta + pages) % pages;
    this.candidateIndex = Math.min(this.candidates.length - 1, nextPage * CANDIDATE_PAGE_SIZE + offset);
  }

  insertPaste(text: string): ComposerState {
    this.lastCommit = '';
    if (!this.isComposing() || !text) return this.getState();
    this.closeCandidates();
    if (!this.current.empty) this.finalizeCurrent(true);
    for (const character of text) {
      if (character === '\r') continue;
      this.insertLiteral(character);
    }
    return this.getState();
  }

  insertSymbol(text: string): ComposerState {
    this.lastCommit = '';
    this.insertOrCommit(text);
    return this.getState();
  }

  chooseCandidate(index: number): void {
    const chosen = this.candidates[index];
    if (!chosen) return;
    if (this.associationOpen) {
      this.applyAssociation(chosen);
      return;
    }
    if (this.punctuationOpen) {
      this.punctuationOpen = false;
      this.candidatesOpen = false;
      this.candidates = [];
      this.insertOrCommit(chosen.text);
      return;
    }

    const start = chosen.start ?? this.targetIndex();
    const span = Math.max(1, chosen.reading.split(' ').filter(Boolean).length);
    const end = Math.min(this.slots.length, start + span);
    const chars = [...chosen.text];
    const splitAcrossSlots = chars.length === end - start && /^[\p{Script=Han}]+$/u.test(chosen.text);

    if (!splitAcrossSlots) {
      const slot = this.slots[start];
      const readingChoice = isReadingText(chosen.text);
      if (slot) {
        slot.text = chosen.text;
        slot.locked = true;
        slot.fromPhrase = chars.length > 1;
        if (readingChoice) slot.literal = true;
      }
      this.slots.splice(start + 1, Math.max(0, end - start - 1));
      if (!readingChoice) {
        this.dict.learn(chosen.text);
        this.dict.remember(chosen.reading, chosen.text);
      }
      this.candidatesOpen = false;
      this.candidates = [];
      this.convertUnlocked();
      this.caret = Math.min(this.slots.length, start + 1);
      this.cursor = this.targetIndex();
      return;
    }

    for (let i = start; i < end; i += 1) {
      const slot = this.slots[i];
      if (!slot) continue;
      slot.text = chars[i - start] ?? slot.text;
      slot.locked = true;
      if (chars.length > 1) slot.fromPhrase = true;
    }
    this.dict.learn(chosen.text);
    this.dict.remember(chosen.reading, chosen.text);
    this.candidatesOpen = false;
    this.candidates = [];
    this.convertUnlocked();
    this.caret = Math.min(this.slots.length, end);
    this.cursor = this.targetIndex();
  }

  private handleCandidateKeys(key: string): boolean {
    if (key === 'Escape') {
      this.candidatesOpen = false;
      this.punctuationOpen = false;
      this.candidates = [];
      return true;
    }
    if (key === 'ArrowRight') {
      this.moveCandidatePage(1);
      return true;
    }
    if (key === 'ArrowLeft') {
      this.moveCandidatePage(-1);
      return true;
    }
    if (key === 'ArrowDown') {
      this.moveCandidateOnPage(1);
      return true;
    }
    if (key === 'ArrowUp') {
      this.moveCandidateOnPage(-1);
      return true;
    }
    if (key === ' ' || key === 'PageDown') {
      this.moveCandidatePage(1);
      return true;
    }
    if (key === 'PageUp') {
      this.moveCandidatePage(-1);
      return true;
    }
    if (key === 'Enter') {
      this.chooseCandidate(this.candidateIndex);
      return true;
    }
    if (/^[1-9]$/.test(key)) {
      this.chooseCandidate(this.candidatePageStart() + Number(key) - 1);
      return true;
    }
    if (this.punctuationOpen) return true;
    this.closeCandidates();
    return false;
  }

  private inputSymbol(symbol: string): void {
    if (this.current.canAccept(symbol)) {
      this.current.accept(symbol);
      if (this.layout === 'hsu') rewriteHsu(this.current);
      if (this.current.complete) this.finalizeCurrent(false);
      else this.closeCandidates();
      return;
    }
    if (!this.current.empty) this.finalizeCurrent(true);
    if (this.current.canAccept(symbol)) {
      this.current.accept(symbol);
      if (this.layout === 'hsu') rewriteHsu(this.current);
      if (this.current.complete) this.finalizeCurrent(false);
    }
  }

  private handleSpace(): void {
    if (!this.current.empty) {
      if (!this.current.tone) this.current.tone = 'ˉ';
      if (this.layout === 'hsu') rewriteHsu(this.current);
      this.finalizeCurrent(false);
      return;
    }
    if (this.slots.length > 0) {
      this.commitComposition(true);
      return;
    }
    this.commitText(' ');
  }

  private finalizeCurrent(loose: boolean): void {
    if (this.current.empty) return;
    const builder = this.current.clone();
    this.slots.splice(this.caret, 0, {
      builder,
      text: builder.reading,
      locked: false,
      loose: loose && !builder.complete,
      literal: false,
      fromPhrase: false,
    });
    this.caret += 1;
    this.current.clear();
    this.cursor = this.targetIndex();
    this.convertUnlocked();
    this.closeCandidates();
  }

  private convertUnlocked(): void {
    if (this.slots.length === 0) return;
    const original = this.slots;
    const rebuilt: Slot[] = [];
    let preceding = [...this.committedTail].at(-1) ?? '';
    let index = 0;
    while (index < original.length) {
      if (original[index]!.literal) {
        rebuilt.push(original[index]!);
        preceding = [...original[index]!.text].at(-1) ?? preceding;
        index += 1;
        continue;
      }
      let end = index;
      while (end < original.length && !original[end]!.literal) end += 1;
      this.slots = original.slice(index, end);
      this.convertRange(preceding);
      preceding = [...(this.slots.at(-1)?.text ?? '')].at(-1) ?? preceding;
      rebuilt.push(...this.slots);
      index = end;
    }
    this.slots = rebuilt;
    this.applyDateTimeUnits();
    this.applyParticleContext();
    this.applyOrdinalDi();
  }

  private contextScore(prev: string, text: string, end: number, readings: string[] = [], loose = false): number {
    const mode = this.settings.association;
    if (mode === 'off') return 0;
    const forward = this.dict.sequenceScore(prev, text, readings, loose);
    const chars = [...text];
    let next = '';
    for (let i = end; i < this.slots.length && !next; i += 1) {
      const candidate = [...(this.slots[i]?.text ?? '')][0] ?? '';
      if (/^\p{Script=Han}$/u.test(candidate)) next = candidate;
    }
    let backward = 0;
    for (let i = 0; i < chars.length; i += 1) {
      const after = chars[i + 1] ?? next;
      const afterReading = i + 1 < chars.length ? (readings[i + 1] ?? '') : '';
      if (after) backward += this.dict.charLogProbFor(chars[i] ?? '', after, afterReading, loose);
    }
    if (mode === 'forward') return forward;
    if (mode === 'backward') return backward;
    if (mode === 'forward-then-backward') return forward + 0.35 * backward;
    return backward + 0.35 * forward;
  }

  private correlativeTargets(): Map<number, string> {
    const targets = new Map<number, string>();
    const definitions = [
      { reading: 'ㄩㄝˋ', base: 'ㄩㄝ', character: '越' },
      { reading: 'ㄩˋ', base: 'ㄩ', character: '愈' },
    ];
    for (const definition of definitions) {
      const positions: number[] = [];
      this.slots.forEach((slot, index) => {
        if (slot.literal) return;
        const reading = slot.builder.reading;
        if (reading === definition.reading || (slot.loose && stripTone(reading) === definition.base)) {
          positions.push(index);
        }
      });
      for (let a = 0; a < positions.length; a += 1) {
        const start = positions[a]!;
        const first = this.slots[start];
        if (!first) continue;
        if (!this.dict.lookupChars(first.builder.reading, first.loose).includes(definition.character)) continue;
        for (let b = a + 1; b < positions.length; b += 1) {
          const end = positions[b]!;
          const gap = end - start - 1;
          if (gap < 1) continue;
          if (gap > 6) break;
          // A correlative pattern needs the B clause after the second occurrence.
          if (end >= this.slots.length - 1) continue;
          targets.set(start, definition.character);
          targets.set(end, definition.character);
          break;
        }
      }
    }
    return targets;
  }

  private convertRange(precedingChar = ''): void {
    const n = this.slots.length;
    if (n === 0) return;
    const freezeEnd = this.slots.reduce((end, slot, index) => (slot.locked ? index : end), -1);
    const correlative = this.correlativeTargets();
    // Only user-locked syllables are frozen. Phrase choice is decided by dictionary
    // frequency + length bonus each time (好意→好意思, 常用詞→常用詞語).
    const hardFrozen = (index: number) => index <= freezeEnd || Boolean(this.slots[index]?.locked);
    const phraseCovered = new Array<boolean>(n).fill(false);
    for (let start = 0; start < n; start += 1) {
      if (hardFrozen(start) || this.slots[start]!.literal) continue;
      const readings: string[] = [];
      let loose = false;
      for (let len = 1; len <= Math.min(6, n - start); len += 1) {
        const slot = this.slots[start + len - 1]!;
        if (slot.literal || hardFrozen(start + len - 1)) break;
        readings.push(slot.builder.reading);
        loose = loose || slot.loose;
        if (len < 2) continue;
        let forced = false;
        for (let offset = 0; offset < len; offset += 1) {
          if (correlative.has(start + offset)) forced = true;
        }
        if (forced) continue;
        const hasPhrase = this.dict
          .candidatesFor([...readings], loose)
          .some(
            (item) =>
              [...item.text].length === len &&
              /^[\p{Script=Han}]+$/u.test(item.text) &&
              !this.dict.isRare(item.text),
          );
        if (hasPhrase) {
          for (let offset = 0; offset < len; offset += 1) phraseCovered[start + offset] = true;
        }
      }
    }

    interface PathState {
      score: number;
      prevPos: number;
      prevChar: string;
      text: string;
      lastChar: string;
    }

    const states: Array<Map<string, PathState>> = Array.from({ length: n + 1 }, () => new Map());
    states[0]!.set('', { score: 0, prevPos: -1, prevChar: '', text: '', lastChar: '' });

    const remember = (pos: number, state: PathState): void => {
      const current = states[pos]!.get(state.lastChar);
      if (!current || state.score > current.score) states[pos]!.set(state.lastChar, state);
      if (states[pos]!.size > 16) {
        const kept = [...states[pos]!.values()].sort((a, b) => b.score - a.score).slice(0, 16);
        states[pos] = new Map(kept.map((item) => [item.lastChar, item]));
      }
    };

    for (let i = 0; i < n; i += 1) {
      const incoming = [...states[i]!.values()];
      if (incoming.length === 0) continue;
      const currentSlot = this.slots[i]!;
      const startsPhrase = Boolean(phraseCovered[i]);

      for (const state of incoming) {
        if (hardFrozen(i)) {
          const text = currentSlot.text;
          const lastChar = [...text].at(-1) ?? state.lastChar;
          remember(i + 1, {
            score: state.score + 50 + this.contextScore(state.lastChar, text, i + 1, currentSlot.builder.reading ? [currentSlot.builder.reading] : [], currentSlot.loose),
            prevPos: i,
            prevChar: state.lastChar,
            text,
            lastChar,
          });
          continue;
        }

        for (let len = 1; len <= Math.min(6, n - i); len += 1) {
          const span = this.slots.slice(i, i + len);
          if (span.some((_, offset) => hardFrozen(i + offset))) break;
          let containsForced = false;
          for (let offset = 0; offset < len; offset += 1) {
            if (correlative.has(i + offset)) containsForced = true;
          }
          if (containsForced && (len !== 1 || !correlative.has(i))) continue;
          const readings = span.map((slot) => slot.builder.reading);
          const loose = span.some((slot) => slot.loose);
          const candidates = this.dict
            .candidatesFor(readings, loose)
            .filter((item) => [...item.text].length === len && /^[\p{Script=Han}]+$/u.test(item.text));
          const commonOptions = candidates.filter((item) => !this.dict.isRare(item.text));
          const options = (commonOptions.length ? commonOptions : candidates).slice(0, 12);
          let texts: string[] = [];
          if (correlative.has(i) && len === 1) {
            texts = [correlative.get(i)!];
          } else if (options.length) {
            texts = options.map((item) => item.text);
          } else if (len === 1) {
            const choice = this.dict
              .candidatesFor([readings[0] ?? ''], span[0]?.loose)
              .filter((item) => [...item.text].length === 1 && /^\p{Script=Han}$/u.test(item.text));
            const picked = choice.find((item) => !this.dict.isRare(item.text)) ?? choice[0];
            texts = [picked?.text ?? readings[0] ?? ''];
          }
          // Prefer the primary char after a phrase only when this syllable cannot
          // form a dictionary word with the previous syllable (何必+問, not 文;
          // but 詞+語 → 詞語 must still win over 與).
          const previous = i === 0 ? precedingChar : state.lastChar;
          const contextReading = stripTone(readings[0] ?? '');
          const degreeBefore = '多很太好真超最更夠挺蠻麼'.includes(previous);
          let nextFirst = '';
          if (i + 1 < n) {
            const nextSlot = this.slots[i + 1]!;
            let nextWord = '';
            if (i + 2 < n) {
              const afterNext = this.slots[i + 2]!;
              const phraseOptions = this.dict
                .candidatesFor([nextSlot.builder.reading, afterNext.builder.reading], nextSlot.loose || afterNext.loose)
                .filter(
                  (item) =>
                    [...item.text].length === 2 &&
                    /^[\p{Script=Han}]+$/u.test(item.text) &&
                    !this.dict.isRare(item.text),
                );
              if (phraseOptions.length) nextWord = phraseOptions[0]!.text;
            }
            if (!nextWord) nextWord = this.dict.lookupChars(nextSlot.builder.reading, nextSlot.loose)[0] ?? '';
            nextFirst = [...nextWord][0] ?? '';
          }
          let contextPreferredChar = '';
          if (len === 1) {
            if (degreeBefore && contextReading === 'ㄗㄠ') contextPreferredChar = '糟';
            else if (degreeBefore && contextReading === 'ㄈㄢ') contextPreferredChar = '煩';
            else if (
              contextReading === 'ㄉㄜ' &&
              ADVERB_END_CHARS.has(previous) &&
              VERB_START_CHARS.has(nextFirst)
            ) {
              contextPreferredChar = '地';
            } else if (
              readings[0] === 'ㄧˇ' &&
              VERB_START_CHARS.has(previous) &&
              VERB_START_CHARS.has(nextFirst)
            ) {
              contextPreferredChar = '已';
            } else if (
              readings[0] === 'ㄗㄞˋ' &&
              VERB_START_CHARS.has(nextFirst) &&
              (!previous || !'我你他她它們正仍還'.includes(previous))
            ) {
              contextPreferredChar = '再';
            }
          }
          const contextPreferred = Boolean(contextPreferredChar);
          const afterPhrase = i > 0 && Boolean(this.slots[i - 1]?.fromPhrase) && len === 1;
          let primary: string | undefined;
          if (afterPhrase && !startsPhrase && !contextPreferred) {
            const prev = this.slots[i - 1]!;
            const pairExists = this.dict
              .candidatesFor([prev.builder.reading, readings[0] ?? ''], prev.loose || Boolean(span[0]?.loose))
              .some((item) => [...item.text].length === 2);
            if (!pairExists) {
              const choices = this.dict
                .candidatesFor([readings[0] ?? ''], span[0]?.loose)
                .filter((item) => [...item.text].length === 1 && /^\p{Script=Han}$/u.test(item.text));
              primary = (choices.find((item) => !this.dict.isRare(item.text)) ?? choices[0])?.text;
            }
          }
          const unitChars = len === 1 ? preferredUnitChars(readings[0] ?? '', loose) : [];
          const habitReading = readings.join(' ');
          for (const text of texts) {
            const lastChar = [...text].at(-1) ?? state.lastChar;
            const fromDictionary = options.some((item) => item.text === text);
            const keepPhrase =
              fromDictionary && len > 1 && text === span.map((slot) => slot.text).join('') ? 1.5 : 0;
            const phraseBonus =
              fromDictionary && len > 1
                ? 12 * (len - 1) * (this.dict.phraseFrequency(text) > 0 ? 1 : 1 / 6)
                : 0;
            const unitBoost = len === 1 && unitChars.includes(text) && isNumeralChar(previous) ? 4 : 0;
            const contextBoost = text === contextPreferredChar ? 8 : 0;
            const habitScore =
              len === 1 && (startsPhrase || contextPreferred)
                ? 0
                : this.dict.habitBonus(text, habitReading, 6);
            remember(i + len, {
              score:
                state.score +
                this.contextScore(state.lastChar, text, i + len, readings, loose) +
                0.18 * this.dict.scoreForConversion(text, readings[0] ?? '', loose) +
                phraseBonus +
                keepPhrase +
                unitBoost +
                contextBoost +
                habitScore +
                (primary && text === primary ? 8 : 0),
              prevPos: i,
              prevChar: state.lastChar,
              text,
              lastChar,
            });
          }
        }
      }
    }

    const ending = [...states[n]!.values()].sort((a, b) => b.score - a.score)[0];
    const pieces: string[] = [];
    let walk = n;
    let cursor = ending?.lastChar ?? '';
    while (walk > 0) {
      const state = states[walk]!.get(cursor);
      if (!state) {
        pieces.push(this.slots[walk - 1]?.text || '');
        walk -= 1;
        cursor = [...(this.slots[walk]?.text ?? '')].at(-1) ?? '';
        continue;
      }
      pieces.push(state.text || this.slots[walk - 1]?.text || '');
      cursor = state.prevChar;
      walk = state.prevPos >= 0 ? state.prevPos : walk - 1;
    }
    pieces.reverse();

    const nextSlots: Slot[] = [];
    let slotIndex = 0;
    for (const piece of pieces) {
      const current = this.slots[slotIndex];
      if (current && hardFrozen(slotIndex)) {
        nextSlots.push({ ...current, text: current.text });
        slotIndex += 1;
        continue;
      }
      const chars = [...piece];
      for (let i = 0; i < chars.length; i += 1) {
        const slot = this.slots[slotIndex + i];
        if (!slot) break;
        nextSlots.push({ ...slot, text: chars[i] ?? slot.text, fromPhrase: chars.length > 1 });
      }
      slotIndex += Math.max(chars.length, 1);
    }

    if (nextSlots.length === this.slots.length) {
      this.slots = nextSlots;
      return;
    }

    this.slots = this.slots.map((slot, index) => ({
      ...slot,
      text: hardFrozen(index) ? slot.text : (this.dict.lookupChars(slot.builder.reading, slot.loose)[0] ?? slot.builder.reading),
    }));
  }

  private openCandidates(): void {
    if (!this.current.empty) this.finalizeCurrent(true);
    if (this.slots.length === 0) return;
    this.cursor = this.targetIndex();
    if (this.slots[this.cursor]?.literal) return;
    const chars: Candidate[] = [];
    const phrases: Candidate[] = [];
    const seen = new Set<string>();
    const take = (items: Candidate[], start: number, phrase: boolean): void => {
      for (const item of items) {
        if (seen.has(item.text)) continue;
        seen.add(item.text);
        const next = { ...item, start };
        if (phrase && [...item.text].length > 1) phrases.push(next);
        else chars.push(next);
      }
    };

    take(this.dict.candidatesFor([this.slots[this.cursor]!.builder.reading], this.slots[this.cursor]!.loose), this.cursor, false);

    if (this.settings.phraseCandidates) {
      const forwardLimit = Math.min(6, this.slots.length - this.cursor);
      const readings: string[] = [];
      let loose = false;
      for (let len = 1; len <= forwardLimit; len += 1) {
        const slot = this.slots[this.cursor + len - 1]!;
        if (slot.literal) break;
        readings.push(slot.builder.reading);
        loose = loose || slot.loose;
        if (len > 1) take(this.dict.candidatesFor([...readings], loose), this.cursor, true);
      }

      if (this.cursor === this.slots.length - 1) {
        const backwardLimit = Math.min(6, this.cursor + 1);
        for (let len = 2; len <= backwardLimit; len += 1) {
          const start = this.cursor - len + 1;
          const span = this.slots.slice(start, this.cursor + 1);
          if (span.some((slot) => slot.literal)) break;
          take(
            this.dict.candidatesFor(
              span.map((slot) => slot.builder.reading),
              span.some((slot) => slot.loose),
            ),
            start,
            true,
          );
        }
      }
      phrases.sort((left, right) => right.score - left.score || [...right.text].length - [...left.text].length);
    }

    this.candidates = chars.length ? [chars[0]!, ...phrases, ...chars.slice(1)] : phrases;
    for (let index = 0; index < this.candidates.length; index += 1) {
      const item = this.candidates[index]!;
      if (item.start === undefined || item.start >= this.cursor) continue;
      const itemChars = [...item.text];
      if (item.start + itemChars.length - 1 !== this.cursor) continue;
      let matches = true;
      for (let offset = 0; offset < itemChars.length; offset += 1) {
        if ((this.slots[item.start + offset]?.text ?? '') !== itemChars[offset]) {
          matches = false;
          break;
        }
      }
      if (matches) {
        if (index > 0) {
          const [chosen] = this.candidates.splice(index, 1);
          if (chosen) this.candidates.unshift(chosen);
        }
        break;
      }
    }
    const targetSlot = this.slots[this.cursor];
    const unitChars = preferredUnitChars(targetSlot?.builder.reading ?? '', Boolean(targetSlot?.loose));
    if (unitChars.length && isNumeralChar(this.precedingChar(this.cursor))) {
      const unitIndex = this.candidates.findIndex((item) => unitChars.includes(item.text));
      if (unitIndex > 0) {
        const [chosen] = this.candidates.splice(unitIndex, 1);
        if (chosen) this.candidates.unshift(chosen);
      }
    }
    const next = this.slots[this.cursor + 1];
    if (next && startsWithNumeral(next.text)) {
      const ordinal = this.candidates.findIndex((item) => item.text === '第');
      if (ordinal > 0) {
        const [chosen] = this.candidates.splice(ordinal, 1);
        if (chosen) this.candidates.unshift(chosen);
      }
    }
    this.placeReadingOnFirstPage();
    this.candidatesOpen = this.candidates.length > 0;
    this.candidateIndex = 0;
    this.punctuationOpen = false;
    this.associationOpen = false;
    this.associationSeed = '';
  }

  private applyParticleContext(): void {
    for (let i = 1; i + 1 < this.slots.length; i += 1) {
      const slot = this.slots[i]!;
      if (slot.literal || slot.locked) continue;
      if (stripTone(slot.builder.reading) !== 'ㄉㄜ') continue;
      if (slot.text !== '的' && slot.text !== '得') continue;
      const prev = [...(this.slots[i - 1]?.text ?? '')].at(-1) ?? '';
      const next = [...(this.slots[i + 1]?.text ?? '')][0] ?? '';
      if (ADVERB_END_CHARS.has(prev) && VERB_START_CHARS.has(next)) {
        slot.text = '地';
        slot.fromPhrase = false;
      }
    }
  }

  private applyDateTimeUnits(): void {
    if (!this.slots.length) return;
    interface DateToken {
      index: number;
      kind: 'unit' | 'ambigTime' | 'num' | 'literalNum' | 'other';
      unit?: string;
      reading?: string;
    }
    const tokens: DateToken[] = this.slots.map((slot, index) => {
      if (slot.literal) {
        const chars = [...slot.text];
        if (chars.length && chars.every((character) => DATE_DIGITS.includes(character))) {
          return { index, kind: 'literalNum' };
        }
        return { index, kind: 'other' };
      }
      const reading = slot.builder.reading;
      if (reading === 'ㄕˊ') return { index, kind: 'ambigTime', reading };
      if (DATE_UNIT_CHARS[reading]) return { index, kind: 'unit', unit: DATE_UNIT_CHARS[reading], reading };
      if (DATE_NUMERAL_CHARS[reading]) return { index, kind: 'num', reading };
      return { index, kind: 'other' };
    });
    const isDateTimeToken = (token: DateToken) =>
      token.kind === 'unit' || token.kind === 'ambigTime' || token.kind === 'num' || token.kind === 'literalNum';
    const setText = (token: DateToken, text: string): void => {
      const slot = this.slots[token.index];
      if (!slot || slot.literal || slot.locked) return;
      slot.text = text;
      slot.fromPhrase = false;
    };

    let cursor = 0;
    while (cursor < tokens.length) {
      if (!isDateTimeToken(tokens[cursor]!)) {
        cursor += 1;
        continue;
      }
      let end = cursor;
      while (end < tokens.length && isDateTimeToken(tokens[end]!)) end += 1;
      const run = tokens.slice(cursor, end);
      const unitCount = run.filter((token) => token.kind === 'unit' && token.unit !== '至').length;
      const ambigCount = run.filter((token) => token.kind === 'ambigTime').length;
      let hasRange = false;
      for (let i = 1; i < run.length - 1; i += 1) {
        if (run[i]!.kind === 'unit' && run[i]!.unit === '至') hasRange = true;
      }
      if (unitCount >= 2 || hasRange || (unitCount >= 1 && ambigCount >= 2)) {
        for (let i = 0; i < run.length; i += 1) {
          const token = run[i]!;
          if (token.kind === 'unit') {
            setText(token, token.unit ?? '');
            continue;
          }
          if (token.kind === 'num') {
            const mapped = DATE_NUMERAL_CHARS[token.reading ?? ''] ?? '';
            if (mapped) setText(token, mapped);
            continue;
          }
          if (token.kind !== 'ambigTime') continue;
          const prev = i > 0 ? run[i - 1] : undefined;
          const next = i < run.length - 1 ? run[i + 1] : undefined;
          let resolved = '十';
          if (prev?.kind === 'literalNum') {
            resolved = '時';
          } else if (prev?.kind === 'unit') {
            const nextUnit = next?.kind === 'unit' ? next.unit : '';
            resolved = ['分', '秒', '點'].includes(nextUnit ?? '') ? '時' : '十';
          } else if (prev?.kind === 'num' || prev?.kind === 'ambigTime') {
            if (next?.kind === 'num') {
              let look = i + 1;
              while (look < run.length && (run[look]!.kind === 'num' || run[look]!.kind === 'ambigTime')) look += 1;
              const nextUnit = run[look]?.kind === 'unit' ? run[look]!.unit : '';
              resolved = ['分', '秒', '點'].includes(nextUnit ?? '') ? '時' : '十';
            } else {
              resolved = '十';
            }
          } else if (!prev) {
            const nextUnit = next?.kind === 'unit' ? next.unit : '';
            resolved = ['分', '秒', '點'].includes(nextUnit ?? '') ? '時' : '十';
          }
          setText(token, resolved);
        }
      }
      cursor = end;
    }
  }

  private applyOrdinalDi(): void {
    for (let i = 0; i + 1 < this.slots.length; i += 1) {
      const slot = this.slots[i]!;
      const next = this.slots[i + 1]!;
      // Do not rewrite a character that already belongs to a phrase such as 目的.
      if (slot.locked || slot.literal || slot.fromPhrase) continue;
      const reading = slot.builder.reading;
      if (reading !== 'ㄉㄧˋ' && !(slot.loose && stripTone(reading) === 'ㄉㄧ')) continue;
      if (!startsWithNumeral(next.text)) continue;
      if (this.dict.lookupChars(reading, slot.loose).includes('第')) slot.text = '第';
    }
  }

  private placeReadingOnFirstPage(): void {
    const slot = this.slots[this.cursor];
    if (!slot || slot.literal) return;
    const reading = displayReading(slot.builder.reading);
    if (!reading) return;
    const existing = this.candidates.findIndex((item) => item.text === reading);
    if (existing >= 0 && existing < CANDIDATE_PAGE_SIZE) return;
    if (existing >= 0) this.candidates.splice(existing, 1);
    const item: Candidate = { text: reading, reading: slot.builder.reading, score: 0, start: this.cursor };
    const index = Math.min(this.candidates.length, CANDIDATE_PAGE_SIZE - 1);
    this.candidates.splice(index, 0, item);
  }

  private openPunctuation(): void {
    this.punctuationOpen = true;
    this.associationOpen = false;
    this.associationSeed = '';
    this.candidatesOpen = true;
    this.candidateIndex = 0;
    this.candidates = PUNCTUATION_PAGE.map((text, index) => ({
      text,
      reading: '`',
      score: PUNCTUATION_PAGE.length - index,
    }));
  }

  private candidatePageStart(): number {
    return Math.floor(this.candidateIndex / CANDIDATE_PAGE_SIZE) * CANDIDATE_PAGE_SIZE;
  }

  private moveCandidate(delta: number): void {
    if (!this.candidates.length) return;
    const next = this.candidateIndex + delta;
    this.candidateIndex = (next + this.candidates.length) % this.candidates.length;
  }

  private moveCandidateOnPage(delta: number): void {
    if (!this.candidates.length) return;
    const next = this.candidateIndex + delta;
    if (next >= 0 && next < this.candidates.length) {
      this.candidateIndex = next;
      return;
    }
    if (this.candidates.length <= CANDIDATE_PAGE_SIZE) return;
    this.candidateIndex = next < 0 ? this.candidates.length - 1 : 0;
  }

  private moveCursor(delta: number): void {
    this.moveCursorTo(this.caret + delta);
  }

  private moveCursorTo(position: number): void {
    if (!this.current.empty) this.finalizeCurrent(true);
    if (this.slots.length === 0) return;
    this.caret = Math.max(0, Math.min(this.slots.length, position));
    this.cursor = this.targetIndex();
    this.closeCandidates();
  }

  private restoreAllReadings(): void {
    this.closeCandidates();
    if (!this.current.empty) this.finalizeCurrent(true);
    for (const slot of this.slots) {
      if (slot.literal) continue;
      const reading = displayReading(slot.builder.reading);
      if (!reading) continue;
      slot.text = reading;
      slot.locked = true;
      slot.fromPhrase = false;
    }
    this.cursor = this.targetIndex();
  }

  private backspace(restoreReading: boolean): void {
    this.closeCandidates();
    if (this.current.backspace()) return;
    if (this.caret <= 0) return;
    const slot = this.slots[this.caret - 1];
    if (!slot) return;
    this.slots.splice(this.caret - 1, 1);
    this.caret -= 1;
    if (restoreReading && !slot.literal && slot.builder.reading) this.current = slot.builder.clone();
    this.cursor = this.targetIndex();
    this.convertUnlocked();
  }

  private deleteForward(): void {
    this.closeCandidates();
    if (this.caret >= this.slots.length) return;
    this.slots.splice(this.caret, 1);
    this.cursor = this.targetIndex();
    this.convertUnlocked();
  }

  private insertOrCommit(text: string): void {
    if (this.isComposing()) this.insertLiteral(text);
    else this.commitText(text);
  }

  private insertLiteral(text: string): void {
    if (!this.current.empty) this.finalizeCurrent(true);
    this.slots.splice(this.caret, 0, {
      builder: new SyllableBuilder(),
      text: toFullWidth(text, this.fullWidth),
      locked: true,
      loose: false,
      literal: true,
      fromPhrase: false,
    });
    this.caret += 1;
    this.cursor = this.targetIndex();
    this.convertUnlocked();
    this.closeCandidates();
  }

  private targetIndex(): number {
    if (this.slots.length === 0) return 0;
    if (this.caret >= this.slots.length) return this.slots.length - 1;
    return this.caret;
  }

  private commitComposition(convertPending: boolean): void {
    if (!this.current.empty && convertPending) this.finalizeCurrent(true);
    const text = this.slots.map((slot) => slot.text).join('');
    this.recordPersonalUse(text);
    this.resetComposition();
    if (text) this.commitText(text);
  }

  private recordPersonalUse(text: string): void {
    const noted = new Set<string>();
    let phrase = '';
    const notePhrase = (item: string) => {
      if ([...item].length < 2 || !/^\p{Script=Han}+$/u.test(item)) return;
      this.dict.noteUse(item);
      noted.add(item);
    };
    const flushPhrase = () => {
      notePhrase(phrase);
      phrase = '';
    };
    for (const slot of this.slots) {
      if (!/^\p{Script=Han}+$/u.test(slot.text)) {
        flushPhrase();
        continue;
      }
      for (const character of slot.text) this.dict.noteUse(character);
      if (slot.fromPhrase) phrase += slot.text;
      else flushPhrase();
    }
    flushPhrase();
    const chars = [...text];
    if (chars.length > 1 && chars.length <= 6 && /^\p{Script=Han}+$/u.test(text) && !noted.has(text)) {
      this.dict.noteUse(text);
    }
  }

  private precedingChar(index: number): string {
    for (let i = index - 1; i >= 0; i -= 1) {
      const chars = [...(this.slots[i]?.text ?? '')];
      if (chars.length) return chars.at(-1) ?? '';
    }
    return [...this.committedTail].at(-1) ?? '';
  }

  private commitText(text: string): void {
    const output = toFullWidth(text, this.fullWidth);
    this.lastCommit += output;
    this.committedTail = [...(this.committedTail + output)].slice(-8).join('');
  }

  private toggleMode(): void {
    this.lastCommit = '';
    if (!this.current.empty) this.finalizeCurrent(true);
    this.closeCandidates();
    this.mode = this.mode === 'zh' ? 'en' : 'zh';
  }

  private isComposing(): boolean {
    return this.slots.length > 0 || !this.current.empty;
  }

  private closeCandidates(): void {
    this.candidatesOpen = false;
    this.punctuationOpen = false;
    this.associationOpen = false;
    this.associationSeed = '';
    this.candidates = [];
    this.candidateIndex = 0;
  }

  private openAssociations(): void {
    if (!this.settings.associationMenu) return;
    if (!this.current.empty) this.finalizeCurrent(true);
    if (this.caret <= 0 || this.slots.length === 0) return;
    const seed = this.associationSeedBeforeCaret();
    if (!seed) return;
    const items = this.dict.associate(seed);
    if (!items.length) return;
    this.associationSeed = seed;
    this.associationOpen = true;
    this.candidates = items.map((item) => ({ ...item, start: this.caret }));
    this.candidateIndex = 0;
    this.candidatesOpen = true;
    this.punctuationOpen = false;
  }

  private associationSeedBeforeCaret(): string {
    const before = this.slots.slice(0, this.caret).map((slot) => slot.text).join('');
    const chars = [...before];
    let start = chars.length;
    while (start > 0 && /^\p{Script=Han}$/u.test(chars[start - 1] ?? '')) start -= 1;
    const han = chars.slice(start);
    if (!han.length) return '';
    const limit = Math.min(9, han.length);
    for (let len = limit; len >= 2; len -= 1) {
      const word = han.slice(han.length - len).join('');
      if (this.dict.hasPhrase(word) && this.dict.associate(word).length) return word;
    }
    return han[han.length - 1] ?? '';
  }

  private applyAssociation(chosen: Candidate): void {
    const seed = this.associationSeed;
    this.closeCandidates();
    if (!seed || !chosen.text.startsWith(seed)) return;
    const seedChars = [...seed];
    const phraseChars = [...chosen.text];
    const remainder = phraseChars.slice(seedChars.length);
    if (!remainder.length) return;
    const readings = chosen.reading.split(/[ -]/).filter(Boolean);
    this.lockSeedSlots(seed);
    const inserted = remainder.map((text, index) => {
      const reading = readings[seedChars.length + index] ?? '';
      return {
        builder: builderFromReading(reading),
        text,
        locked: true,
        loose: false,
        literal: false,
        fromPhrase: true,
      };
    });
    this.slots.splice(this.caret, 0, ...inserted);
    this.caret += inserted.length;
    this.dict.learn(chosen.text);
    this.dict.remember(chosen.reading, chosen.text);
    this.convertUnlocked();
    this.cursor = this.targetIndex();
  }

  private lockSeedSlots(seed: string): void {
    let remaining = [...seed].length;
    for (let i = this.caret - 1; i >= 0 && remaining > 0; i -= 1) {
      const slot = this.slots[i];
      if (!slot) break;
      slot.locked = true;
      remaining -= [...slot.text].length;
    }
  }

  private resetComposition(): void {
    this.slots = [];
    this.current.clear();
    this.cursor = 0;
    this.caret = 0;
    this.closeCandidates();
  }
}

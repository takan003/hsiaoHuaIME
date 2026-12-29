import { Dictionary } from './dictionary.js';
import { displayReading, isBopomofo, isTone, stripTone, SyllableBuilder } from './bopomofo.js';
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

function startsWithNumeral(text: string): boolean {
  const first = [...text][0] ?? '';
  return /^[0-9]$/.test(first) || NUMERALS.has(first);
}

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
    let index = 0;
    while (index < original.length) {
      if (original[index]!.literal) {
        rebuilt.push(original[index]!);
        index += 1;
        continue;
      }
      let end = index;
      while (end < original.length && !original[end]!.literal) end += 1;
      this.slots = original.slice(index, end);
      this.convertRange();
      rebuilt.push(...this.slots);
      index = end;
    }
    this.slots = rebuilt;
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

  private convertRange(): void {
    const n = this.slots.length;
    if (n === 0) return;
    const freezeEnd = this.slots.reduce((end, slot, index) => (slot.locked ? index : end), -1);
    const correlative = this.correlativeTargets();
    // Only user-locked syllables are frozen. Phrase choice is decided by dictionary
    // frequency + length bonus each time (好意→好意思, 常用詞→常用詞語).
    const hardFrozen = (index: number) => index <= freezeEnd || Boolean(this.slots[index]?.locked);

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
          const afterPhrase = i > 0 && Boolean(this.slots[i - 1]?.fromPhrase) && len === 1;
          let primary: string | undefined;
          if (afterPhrase) {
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
          for (const text of texts) {
            const lastChar = [...text].at(-1) ?? state.lastChar;
            const fromDictionary = options.some((item) => item.text === text);
            const keepPhrase =
              fromDictionary && len > 1 && text === span.map((slot) => slot.text).join('') ? 1.5 : 0;
            remember(i + len, {
              score:
                state.score +
                this.contextScore(state.lastChar, text, i + len, readings, loose) +
                0.18 * this.dict.scoreForConversion(text, readings[0] ?? '', loose) +
                (fromDictionary ? 12 * (len - 1) : 0) +
                keepPhrase +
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

  private commitText(text: string): void {
    this.lastCommit += toFullWidth(text, this.fullWidth);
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

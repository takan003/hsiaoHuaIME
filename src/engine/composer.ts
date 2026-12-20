import { Dictionary } from './dictionary.js';
import { displayReading, isBopomofo, SyllableBuilder } from './bopomofo.js';
import { CTRL_PUNCTUATION, mapKey, PUNCTUATION_PAGE } from './layout.js';
import type { Candidate, ComposerState, InputMode, KeyEventLike, LayoutId } from './types.js';

interface Slot {
  builder: SyllableBuilder;
  text: string;
  locked: boolean;
  loose: boolean;
  literal: boolean;
}

export class Composer {
  private dict: Dictionary;
  private mode: InputMode = 'zh';
  private layout: LayoutId = 'daqian';
  private slots: Slot[] = [];
  private current = new SyllableBuilder();
  private cursor = 0;
  private caret = 0;
  private candidates: Candidate[] = [];
  private candidateIndex = 0;
  private candidatesOpen = false;
  private punctuationOpen = false;
  private lastCommit = '';
  private shiftArmed = false;
  private shiftHeld = false;

  constructor(dict: Dictionary) {
    this.dict = dict;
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
      commit: this.lastCommit,
    };
  }

  handleKeyUp(event: KeyEventLike): ComposerState {
    this.lastCommit = '';
    if (event.key === 'Shift') {
      const tapped = this.shiftArmed;
      this.shiftArmed = false;
      this.shiftHeld = false;
      if (tapped) this.toggleMode();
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

    if (meta || alt) return this.getState();

    if (ctrl) {
      const punct = CTRL_PUNCTUATION[key] ?? CTRL_PUNCTUATION[key.toLowerCase()];
      if (punct) this.insertOrCommit(punct);
      return this.getState();
    }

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
        this.backspace();
        return this.getState();
      }
      if (key === 'Enter') {
        this.commitComposition(true);
        return this.getState();
      }
      if (key === 'ArrowDown' || key === 'PageDown') {
        this.openCandidates();
        return this.getState();
      }
      if (key === 'ArrowUp' || key === 'PageUp') {
        if (this.candidatesOpen) this.moveCandidate(-1);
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
      this.backspace();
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
    if (key === 'ArrowDown' || key === 'PageDown') {
      this.openCandidates();
      return this.getState();
    }
    if (key === 'ArrowUp' || key === 'PageUp') {
      if (this.candidatesOpen) this.moveCandidate(-1);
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
    if (key === '`') {
      this.openPunctuation();
      return this.getState();
    }
    if (this.candidatesOpen && /^[1-9]$/.test(key)) {
      this.chooseCandidate(Number(key) - 1);
      return this.getState();
    }

    const mapped = event.literal ? null : mapKey(this.layout, key);
    if (mapped && isBopomofo(mapped)) {
      this.inputSymbol(mapped);
      return this.getState();
    }

    if (key.length === 1) this.insertOrCommit(key);
    return this.getState();
  }

  chooseCandidate(index: number): void {
    const chosen = this.candidates[index];
    if (!chosen) return;
    if (this.punctuationOpen) {
      this.punctuationOpen = false;
      this.candidatesOpen = false;
      this.candidates = [];
      this.insertOrCommit(chosen.text);
      return;
    }

    const start = this.targetIndex();
    const span = Math.max(1, chosen.reading.split(' ').filter(Boolean).length);
    const end = Math.min(this.slots.length, start + span);
    const chars = [...chosen.text];

    if (chars.length !== end - start) {
      this.slots.splice(start, end - start);
      this.candidatesOpen = false;
      this.candidates = [];
      this.convertUnlocked();
      this.commitText(chosen.text);
      if (this.slots.length) this.commitComposition(true);
      this.dict.learn(chosen.text);
      return;
    }

    for (let i = start; i < end; i += 1) {
      const slot = this.slots[i];
      if (!slot) continue;
      slot.text = chars[i - start] ?? slot.text;
      slot.locked = true;
    }
    this.dict.learn(chosen.text);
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
    if (key === 'ArrowDown' || key === 'ArrowRight' || key === ' ') {
      this.moveCandidate(1);
      return true;
    }
    if (key === 'ArrowUp' || key === 'ArrowLeft') {
      this.moveCandidate(-1);
      return true;
    }
    if (key === 'Enter') {
      this.chooseCandidate(this.candidateIndex);
      return true;
    }
    if (/^[1-9]$/.test(key)) {
      this.chooseCandidate(Number(key) - 1);
      return true;
    }
    if (this.punctuationOpen) return true;
    this.candidatesOpen = false;
    this.candidates = [];
    return false;
  }

  private inputSymbol(symbol: string): void {
    if (this.current.canAccept(symbol)) {
      this.current.accept(symbol);
      if (this.current.complete) this.finalizeCurrent(false);
      else this.closeCandidates();
      return;
    }
    if (!this.current.empty) this.finalizeCurrent(true);
    if (this.current.canAccept(symbol)) {
      this.current.accept(symbol);
      if (this.current.complete) this.finalizeCurrent(false);
    }
  }

  private handleSpace(): void {
    if (!this.current.empty) {
      if (!this.current.tone) this.current.tone = 'ˉ';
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
  }

  private convertRange(): void {
    const n = this.slots.length;
    if (n === 0) return;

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
        if (currentSlot.locked) {
          const text = currentSlot.text;
          const lastChar = [...text].at(-1) ?? state.lastChar;
          remember(i + 1, {
            score: state.score + 50 + this.dict.sequenceScore(state.lastChar, text),
            prevPos: i,
            prevChar: state.lastChar,
            text,
            lastChar,
          });
          continue;
        }

        for (let len = 1; len <= Math.min(6, n - i); len += 1) {
          const span = this.slots.slice(i, i + len);
          if (span.some((slot) => slot.locked)) break;
          const readings = span.map((slot) => slot.builder.reading);
          const loose = span.some((slot) => slot.loose);
          const options = this.dict
            .candidatesFor(readings, loose)
            .filter((item) => [...item.text].length === len && /^[\p{Script=Han}]+$/u.test(item.text))
            .slice(0, 12);
          const fallback = readings
            .map((reading, offset) => this.dict.lookupChars(reading, span[offset]?.loose).find((text) => /^\p{Script=Han}$/u.test(text)) ?? reading)
            .join('');
          const texts = options.length ? options.map((item) => item.text) : [fallback];
          for (const text of texts) {
            const lastChar = [...text].at(-1) ?? state.lastChar;
            remember(i + len, {
              score:
                state.score +
                this.dict.sequenceScore(state.lastChar, text) +
                0.18 * this.dict.score(text, readings[0] ?? ''),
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
      const chars = [...piece];
      for (let i = 0; i < chars.length; i += 1) {
        const slot = this.slots[slotIndex + i];
        if (!slot) break;
        nextSlots.push({ ...slot, text: chars[i] ?? slot.text });
      }
      slotIndex += Math.max(chars.length, 1);
    }

    if (nextSlots.length === this.slots.length) {
      this.slots = nextSlots;
      return;
    }

    this.slots = this.slots.map((slot) => ({
      ...slot,
      text: slot.locked ? slot.text : (this.dict.lookupChars(slot.builder.reading, slot.loose)[0] ?? slot.builder.reading),
    }));
  }

  private openCandidates(): void {
    if (!this.current.empty) this.finalizeCurrent(true);
    if (this.slots.length === 0) return;
    this.cursor = this.targetIndex();
    if (this.slots[this.cursor]?.literal) return;
    const collected: Candidate[] = [];
    const readings: string[] = [];
    let loose = false;
    for (let len = 1; len <= Math.min(6, this.slots.length - this.cursor); len += 1) {
      const slot = this.slots[this.cursor + len - 1]!;
      if (slot.literal) break;
      readings.push(slot.builder.reading);
      loose = loose || slot.loose;
      collected.push(...this.dict.candidatesFor([...readings], loose));
    }
    const seen = new Set<string>();
    this.candidates = collected.filter((item) => {
      if (seen.has(item.text)) return false;
      seen.add(item.text);
      return true;
    });
    this.candidatesOpen = this.candidates.length > 0;
    this.candidateIndex = 0;
    this.punctuationOpen = false;
  }

  private openPunctuation(): void {
    this.punctuationOpen = true;
    this.candidatesOpen = true;
    this.candidateIndex = 0;
    this.candidates = PUNCTUATION_PAGE.map((text, index) => ({
      text,
      reading: '`',
      score: PUNCTUATION_PAGE.length - index,
    }));
  }

  private moveCandidate(delta: number): void {
    if (!this.candidates.length) return;
    const next = this.candidateIndex + delta;
    this.candidateIndex = (next + this.candidates.length) % this.candidates.length;
  }

  private moveCursor(delta: number): void {
    if (!this.current.empty) this.finalizeCurrent(true);
    if (this.slots.length === 0) return;
    this.caret = Math.max(0, Math.min(this.slots.length, this.caret + delta));
    this.cursor = this.targetIndex();
    this.closeCandidates();
  }

  private backspace(): void {
    this.closeCandidates();
    if (this.current.backspace()) return;
    if (this.caret <= 0) return;
    const slot = this.slots[this.caret - 1];
    if (!slot) return;
    this.slots.splice(this.caret - 1, 1);
    this.caret -= 1;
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
      text,
      locked: true,
      loose: false,
      literal: true,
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
    this.resetComposition();
    if (text) this.commitText(text);
  }

  private commitText(text: string): void {
    this.lastCommit += text;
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
    this.candidates = [];
    this.candidateIndex = 0;
  }

  private resetComposition(): void {
    this.slots = [];
    this.current.clear();
    this.cursor = 0;
    this.caret = 0;
    this.closeCandidates();
  }
}

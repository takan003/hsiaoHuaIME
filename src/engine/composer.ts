import { Dictionary } from './dictionary.js';
import { displayReading, isBopomofo, SyllableBuilder } from './bopomofo.js';
import { CTRL_PUNCTUATION, mapKey, PUNCTUATION_PAGE } from './layout.js';
import type { Candidate, ComposerState, InputMode, KeyEventLike, LayoutId } from './types.js';

interface Slot {
  builder: SyllableBuilder;
  text: string;
  locked: boolean;
  loose: boolean;
}

export class Composer {
  private dict: Dictionary;
  private mode: InputMode = 'zh';
  private layout: LayoutId = 'daqian';
  private slots: Slot[] = [];
  private current = new SyllableBuilder();
  private cursor = 0;
  private candidates: Candidate[] = [];
  private candidateIndex = 0;
  private candidatesOpen = false;
  private punctuationOpen = false;
  private lastCommit = '';
  private shiftArmed = false;

  constructor(dict: Dictionary) {
    this.dict = dict;
  }

  getState(): ComposerState {
    const converted = this.slots.map((slot) => slot.text).join('');
    const preedit = this.current.empty ? '' : displayReading(this.current.reading);
    return {
      mode: this.mode,
      layout: this.layout,
      composing: this.slots.length > 0 || !this.current.empty || this.punctuationOpen,
      preedit,
      converted,
      composition: `${converted}${preedit}`,
      syllables: this.slots.map((slot) => ({
        reading: slot.builder.reading,
        text: slot.text,
        locked: slot.locked,
      })),
      cursor: this.cursor,
      candidates: this.candidates,
      candidateIndex: this.candidateIndex,
      candidatesOpen: this.candidatesOpen || this.punctuationOpen,
      commit: this.lastCommit,
    };
  }

  handleKeyUp(event: KeyEventLike): ComposerState {
    this.lastCommit = '';
    if (event.key === 'Shift' && this.shiftArmed) {
      this.shiftArmed = false;
      this.toggleMode();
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
      this.shiftArmed = true;
      return this.getState();
    }
    if (key !== 'Shift') this.shiftArmed = false;

    if (meta || alt) return this.getState();

    if (ctrl) {
      const punct = CTRL_PUNCTUATION[key];
      if (punct) this.commitText(punct);
      return this.getState();
    }

    if (this.mode === 'en') {
      if (key.length === 1) this.commitText(key);
      return this.getState();
    }

    if (shift && key.length === 1 && /[A-Za-z]/.test(key)) {
      if (this.isComposing()) this.commitComposition(true);
      this.commitText(key.length === 1 ? key : key);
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

    const mapped = mapKey(this.layout, key);
    if (mapped && isBopomofo(mapped)) {
      this.inputSymbol(mapped);
      return this.getState();
    }

    if (key.length === 1) {
      if (this.isComposing()) this.commitComposition(true);
      this.commitText(key);
    }
    return this.getState();
  }

  chooseCandidate(index: number): void {
    const chosen = this.candidates[index];
    if (!chosen) return;
    if (this.punctuationOpen) {
      this.punctuationOpen = false;
      this.candidatesOpen = false;
      this.candidates = [];
      this.commitText(chosen.text);
      return;
    }

    const start = this.cursor;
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
    this.cursor = Math.min(Math.max(0, this.slots.length - 1), end);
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
    this.slots.push({
      builder,
      text: builder.reading,
      locked: false,
      loose: loose && !builder.complete,
    });
    this.current.clear();
    this.cursor = Math.max(0, this.slots.length - 1);
    this.convertUnlocked();
    this.closeCandidates();
  }

  private convertUnlocked(): void {
    const n = this.slots.length;
    if (n === 0) return;

    const bestScore = Array<number>(n + 1).fill(Number.NEGATIVE_INFINITY);
    const bestPrev = Array<number>(n + 1).fill(0);
    const bestText = Array<string>(n + 1).fill('');
    bestScore[0] = 0;

    for (let i = 0; i < n; i += 1) {
      if (!Number.isFinite(bestScore[i])) continue;
      const currentSlot = this.slots[i]!;
      if (currentSlot.locked) {
        const score = bestScore[i]! + 50;
        if (score > bestScore[i + 1]!) {
          bestScore[i + 1] = score;
          bestPrev[i + 1] = i;
          bestText[i + 1] = currentSlot.text;
        }
        continue;
      }

      for (let len = 1; len <= Math.min(6, n - i); len += 1) {
        const span = this.slots.slice(i, i + len);
        if (span.some((slot) => slot.locked)) break;
        const readings = span.map((slot) => slot.builder.reading);
        const loose = span.some((slot) => slot.loose);
        const options = this.dict.candidatesFor(readings, loose).filter((item) => [...item.text].length === len);
        const fallback = readings
          .map((reading, offset) => this.dict.lookupChars(reading, span[offset]?.loose)[0] ?? reading)
          .join('');
        const texts = options.length ? options.map((item) => item.text) : [fallback];
        for (const text of texts) {
          const score = bestScore[i]! + this.dict.score(text, readings[0] ?? '');
          if (score > bestScore[i + len]!) {
            bestScore[i + len] = score;
            bestPrev[i + len] = i;
            bestText[i + len] = text;
          }
        }
      }
    }

    const pieces: string[] = [];
    let walk = n;
    while (walk > 0) {
      pieces.push(bestText[walk] || this.slots[walk - 1]?.text || '');
      const prev = bestPrev[walk] ?? walk - 1;
      walk = prev < walk ? prev : walk - 1;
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
    this.cursor = Math.min(this.cursor, this.slots.length - 1);
    const collected: Candidate[] = [];
    const readings: string[] = [];
    let loose = false;
    for (let len = 1; len <= Math.min(6, this.slots.length - this.cursor); len += 1) {
      const slot = this.slots[this.cursor + len - 1]!;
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
    if (this.isComposing()) this.commitComposition(true);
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
    if (this.slots.length === 0) return;
    this.cursor = Math.max(0, Math.min(this.slots.length - 1, this.cursor + delta));
    if (this.candidatesOpen) this.openCandidates();
  }

  private backspace(): void {
    this.closeCandidates();
    if (this.current.backspace()) return;
    const last = this.slots.pop();
    if (!last) return;
    this.current = last.builder.clone();
    this.cursor = Math.max(0, this.slots.length - 1);
    this.convertUnlocked();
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
    if (this.isComposing()) this.commitComposition(true);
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
    this.closeCandidates();
  }
}

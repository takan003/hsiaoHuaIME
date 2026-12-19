const INITIALS = new Set('ㄅㄆㄇㄈㄉㄊㄋㄌㄍㄎㄏㄐㄑㄒㄓㄔㄕㄖㄗㄘㄙ'.split(''));
const MEDIALS = new Set('ㄧㄨㄩ'.split(''));
const FINALS = new Set('ㄚㄛㄜㄝㄞㄟㄠㄡㄢㄣㄤㄥㄦ'.split(''));
const TONES = new Set(['ˊ', 'ˇ', 'ˋ', '˙', 'ˉ']);

export function isInitial(symbol: string): boolean {
  return INITIALS.has(symbol);
}

export function isMedial(symbol: string): boolean {
  return MEDIALS.has(symbol);
}

export function isFinal(symbol: string): boolean {
  return FINALS.has(symbol);
}

export function isTone(symbol: string): boolean {
  return TONES.has(symbol);
}

export function isBopomofo(symbol: string): boolean {
  return isInitial(symbol) || isMedial(symbol) || isFinal(symbol) || isTone(symbol);
}

export function stripTone(reading: string): string {
  return reading.replace(/[ˊˇˋ˙ˉ]/g, '');
}

export function hasTone(reading: string): boolean {
  return /[ˊˇˋ˙]/.test(reading);
}

export function displayReading(reading: string): string {
  if (!reading) return '';
  if (hasTone(reading)) return reading.replace(/ˉ/g, '');
  return `${stripTone(reading)}ˉ`;
}

export class SyllableBuilder {
  initial = '';
  medial = '';
  final = '';
  tone = '';

  get empty(): boolean {
    return !this.initial && !this.medial && !this.final && !this.tone;
  }

  get reading(): string {
    const body = `${this.initial}${this.medial}${this.final}`;
    if (!body) return '';
    if (!this.tone || this.tone === 'ˉ') return body;
    return `${body}${this.tone}`;
  }

  get complete(): boolean {
    return Boolean(this.reading) && Boolean(this.tone);
  }

  clone(): SyllableBuilder {
    const next = new SyllableBuilder();
    next.initial = this.initial;
    next.medial = this.medial;
    next.final = this.final;
    next.tone = this.tone;
    return next;
  }

  canAccept(symbol: string): boolean {
    if (isTone(symbol)) return Boolean(this.initial || this.medial || this.final);
    if (isInitial(symbol)) return !this.initial && !this.tone;
    if (isMedial(symbol)) return !this.medial && !this.tone;
    if (isFinal(symbol)) return !this.final && !this.tone;
    return false;
  }

  accept(symbol: string): boolean {
    if (!this.canAccept(symbol)) return false;
    if (isInitial(symbol)) this.initial = symbol;
    else if (isMedial(symbol)) this.medial = symbol;
    else if (isFinal(symbol)) this.final = symbol;
    else if (isTone(symbol)) this.tone = symbol;
    return true;
  }

  backspace(): boolean {
    if (this.tone) {
      this.tone = '';
      return true;
    }
    if (this.final) {
      this.final = '';
      return true;
    }
    if (this.medial) {
      this.medial = '';
      return true;
    }
    if (this.initial) {
      this.initial = '';
      return true;
    }
    return false;
  }

  clear(): void {
    this.initial = '';
    this.medial = '';
    this.final = '';
    this.tone = '';
  }
}

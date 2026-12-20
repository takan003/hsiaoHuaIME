import { expandMacro } from './macros.js';
import { hasTone, stripTone } from './bopomofo.js';
import type { Candidate, DictionaryData } from './types.js';

export class Dictionary {
  readonly data: DictionaryData;
  private userFreq = new Map<string, number>();
  private totalFreq = 1;
  private totalChars = 1;
  private vocabSize = 1;

  constructor(data: DictionaryData) {
    this.data = data;
    this.totalFreq = Object.values(data.freq).reduce((sum, value) => sum + value, 0) + Object.keys(data.freq).length;
    this.totalChars = Object.values(data.charFreq ?? {}).reduce((sum, value) => sum + value, 0) + 1;
    this.vocabSize = Math.max(Object.keys(data.charFreq ?? {}).length, 1);
  }

  learn(text: string): void {
    this.userFreq.set(text, (this.userFreq.get(text) ?? 0) + 8);
  }

  lookupChars(reading: string, loose = false): string[] {
    if (!reading) return [];
    if (!loose && (hasTone(reading) || this.data.charsExact[reading]?.length)) {
      const exact = this.data.charsExact[reading];
      if (exact?.length) return exact;
    }
    return this.data.charsToneless[stripTone(reading)] ?? this.data.charsExact[reading] ?? [];
  }

  lookupPhrases(readings: string[], loose = false): string[] {
    if (readings.length === 0) return [];
    if (readings.length === 1) return this.lookupChars(readings[0] ?? '', loose);
    const exactKey = readings.join('-');
    const looseKey = readings.map(stripTone).join('-');
    if (!loose && readings.every((reading) => hasTone(reading) || Boolean(this.data.charsExact[reading]?.length))) {
      const exact = this.data.phrasesExact[exactKey];
      if (exact?.length) return exact;
    }
    return this.data.phrasesToneless[looseKey] ?? this.data.phrasesExact[exactKey] ?? [];
  }

  score(text: string, reading = ''): number {
    const raw = text.startsWith('MACRO@') ? text : text;
    const freq = this.data.freq[raw] ?? this.data.freq[text] ?? 0;
    const user = this.userFreq.get(text) ?? this.userFreq.get(raw) ?? 0;
    let score = Math.log((freq + 1) / this.totalFreq) + user / 12;
    if (reading && this.data.heterophony[text] === reading) score += 0.35;
    if (raw.startsWith('MACRO@')) score += 0.8;
    return score;
  }

  charLogProb(prev: string, current: string): number {
    const unigram = ((this.data.charFreq?.[current] ?? 0) + 1) / (this.totalChars + this.vocabSize);
    if (!prev) return Math.log(unigram);
    const bigram = this.data.bigram?.[`${prev}\t${current}`] ?? 0;
    const prevCount = this.data.charFreq?.[prev] ?? 0;
    const conditional = (bigram + 0.05) / (prevCount + 5);
    return Math.log(0.82 * conditional + 0.18 * unigram);
  }

  sequenceScore(prev: string, text: string): number {
    let score = 0;
    let cursor = prev;
    for (const character of text) {
      score += this.charLogProb(cursor, character);
      cursor = character;
    }
    return score;
  }

  candidatesFor(readings: string[], loose = false): Candidate[] {
    const reading = readings.join(' ');
    const seen = new Set<string>();
    const items: Candidate[] = [];
    const source = readings.length === 1
      ? this.lookupChars(readings[0] ?? '', loose)
      : this.lookupPhrases(readings, loose);

    for (const raw of source) {
      const text = raw.startsWith('MACRO@') ? expandMacro(raw) : raw;
      if (!text || seen.has(text)) continue;
      seen.add(text);
      items.push({ text, reading, score: this.score(raw, readings[0] ?? '') });
    }

    if (readings.length === 1) {
      for (const text of this.lookupChars(readings[0] ?? '', loose)) {
        if (seen.has(text)) continue;
        seen.add(text);
        items.push({ text, reading, score: this.score(text, readings[0] ?? '') });
      }
    }

    items.sort((a, b) => b.score - a.score || a.text.localeCompare(b.text, 'zh-Hant'));
    return items;
  }
}

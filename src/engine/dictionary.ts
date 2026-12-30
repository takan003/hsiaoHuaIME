import { expandMacro } from './macros.js';
import { hasTone, stripTone } from './bopomofo.js';
import { DEFAULT_SETTINGS, clampWeight, emptyHabits, hasEmoji, isRareText, type CustomPhrase, type ImeSettings, type UserHabits } from './settings.js';
import type { Candidate, DictionaryData } from './types.js';

export class Dictionary {
  readonly data: DictionaryData;
  private userFreq = new Map<string, number>();
  private personalFreq = new Map<string, number>();
  private baseTotalFreq = 1;
  private totalFreq = 1;
  private totalChars = 1;
  private vocabSize = 1;
  private settings: ImeSettings = { ...DEFAULT_SETTINGS };
  private habits: UserHabits = emptyHabits();
  private custom: CustomPhrase[] = [];
  private big5 = new Set<string>();
  private phraseIndexReady = false;
  private phrasesByHead = new Map<string, { text: string; reading: string }[]>();
  private phraseTexts = new Set<string>();

  constructor(data: DictionaryData) {
    this.data = data;
    this.baseTotalFreq = Object.values(data.freq).reduce((sum, value) => sum + value, 0) + Object.keys(data.freq).length;
    this.totalFreq = this.baseTotalFreq;
    this.totalChars = Object.values(data.charFreq ?? {}).reduce((sum, value) => sum + value, 0) + 1;
    this.vocabSize = Math.max(Object.keys(data.charFreq ?? {}).length, 1);
    this.big5 = new Set([...(data.big5Han ?? '')]);
    this.refreshPersonalTotal();
  }

  currentSettings(): ImeSettings {
    return this.settings;
  }

  configure(settings: ImeSettings, habits: UserHabits, custom: CustomPhrase[]): void {
    this.settings = {
      ...DEFAULT_SETTINGS,
      ...settings,
      inputFont: settings.inputFont || DEFAULT_SETTINGS.inputFont,
      mcbWeight: clampWeight(settings.mcbWeight, DEFAULT_SETTINGS.mcbWeight),
      mineWeight: clampWeight(settings.mineWeight, DEFAULT_SETTINGS.mineWeight),
    };
    this.habits = habits;
    this.custom = custom;
    this.phraseIndexReady = false;
    this.refreshPersonalTotal();
  }

  learn(text: string): void {
    this.userFreq.set(text, (this.userFreq.get(text) ?? 0) + 8);
  }

  noteUse(text: string): void {
    if (!text) return;
    this.personalFreq.set(text, (this.personalFreq.get(text) ?? 0) + 1);
    this.refreshPersonalTotal();
  }

  personalCount(text: string): number {
    return this.personalFreq.get(text) ?? 0;
  }

  setPersonalFreq(added: Record<string, number>): void {
    this.personalFreq = new Map(Object.entries(added).filter(([, count]) => Number.isFinite(count) && count > 0));
    this.refreshPersonalTotal();
  }

  private weights(): { mcb: number; mine: number } {
    let mcb = clampWeight(this.settings.mcbWeight, DEFAULT_SETTINGS.mcbWeight) / 100;
    let mine = clampWeight(this.settings.mineWeight, DEFAULT_SETTINGS.mineWeight) / 100;
    if (mcb === 0 && mine === 0) mcb = 1;
    return { mcb, mine };
  }

  private refreshPersonalTotal(): void {
    let added = 0;
    for (const count of this.personalFreq.values()) added += Math.max(0, count);
    const { mcb, mine } = this.weights();
    this.totalFreq = this.baseTotalFreq * mcb + (this.baseTotalFreq + added) * mine;
    if (this.totalFreq < 1) this.totalFreq = 1;
  }

  private baseTextFreq(text: string, raw: string, reading = '', loose = false): number {
    let base = this.data.freq[raw] ?? this.data.freq[text] ?? 0;
    if (reading && [...text].length === 1) {
      const baseKey = `${text}\t${stripTone(reading)}`;
      if (loose) {
        base = this.data.charBaseFreq?.[baseKey] ?? base;
      } else {
        base = this.data.charExactFreq?.[`${text}\t${reading}`] ?? this.data.charBaseFreq?.[baseKey] ?? base;
      }
    }
    return base;
  }

  private blendedFreq(text: string, raw: string, reading = '', loose = false): number {
    const base = this.baseTextFreq(text, raw, reading, loose);
    const added = this.personalFreq.get(text) ?? this.personalFreq.get(raw) ?? 0;
    const { mcb, mine } = this.weights();
    return base * mcb + (base + added) * mine;
  }

  readingLogProb(text: string, reading: string, loose = false): number {
    const freq = this.baseTextFreq(text, text, reading, loose);
    return Math.log((freq + 1) / (this.totalChars + this.vocabSize));
  }

  remember(reading: string, text: string): void {
    if (this.settings.candidateHabit) {
      const bucket = this.habits.chars[reading] ?? {};
      bucket[text] = (bucket[text] ?? 0) + 1;
      this.habits.chars[reading] = bucket;
    }
    if (this.settings.associationHabit && [...text].length > 1) {
      this.habits.phrases[text] = (this.habits.phrases[text] ?? 0) + 1;
    }
    if (this.settings.customHabit && this.custom.some((item) => item.text === text)) {
      this.habits.custom[text] = (this.habits.custom[text] ?? 0) + 1;
    }
  }

  lookupChars(reading: string, loose = false): string[] {
    if (!reading) return [];
    if (!loose && hasTone(reading)) return this.data.charsExact[reading] ?? [];
    if (!loose && this.data.charsExact[reading]?.length) return this.data.charsExact[reading] ?? [];
    return this.data.charsToneless[stripTone(reading)] ?? this.data.charsExact[reading] ?? [];
  }

  lookupPhrases(readings: string[], loose = false): string[] {
    if (readings.length === 0) return [];
    if (readings.length === 1) return this.lookupChars(readings[0] ?? '', loose);
    const exactKey = readings.join('-');
    const looseKey = readings.map(stripTone).join('-');
    let found: string[] = [];
    if (!loose && readings.every((reading) => hasTone(reading) || Boolean(this.data.charsExact[stripTone(reading)]?.length))) {
      const exact = this.data.phrasesExact[exactKey];
      if (exact?.length) found = exact;
    }
    if (!found.length) found = this.data.phrasesToneless[looseKey] ?? this.data.phrasesExact[exactKey] ?? [];
    const extra = this.custom
      .filter((item) => item.reading === readings.join(' ') || (loose && item.reading.split(' ').map(stripTone).join(' ') === readings.map(stripTone).join(' ')))
      .map((item) => item.text);
    return [...extra, ...found].filter((text) => this.matchesMarkedTones(text, readings, loose));
  }

  private matchesMarkedTones(text: string, readings: string[], loose = false): boolean {
    const chars = [...text];
    if (chars.length !== readings.length) return true;
    return readings.every((reading, index) => {
      const ch = chars[index] ?? '';
      if (hasTone(reading)) {
        return (this.data.charsExact[reading] ?? []).includes(ch);
      }
      // Unmarked / ˉ is 陰平. Strict mode must not accept ㄒㄧㄢˊ as ㄒㄧㄢˉ.
      if (loose) return true;
      const firstTone = this.data.charsExact[stripTone(reading)] ?? this.data.charsExact[reading] ?? [];
      if (!firstTone.length) return true;
      return firstTone.includes(ch);
    });
  }

  score(text: string, reading = '', loose = false): number {
    return this.baseScore(text, reading, loose) + this.habitBonus(text, reading);
  }

  habitBonus(text: string, reading = '', weight = 8): number {
    let count = 0;
    if (this.settings.candidateHabit) count += this.habits.chars[reading]?.[text] ?? 0;
    if (this.settings.associationHabit) count += this.habits.phrases[text] ?? 0;
    if (this.settings.customHabit) count += this.habits.custom[text] ?? 0;
    return count * weight;
  }

  charHabitBonus(text: string, readings: string[], weight = 8): number {
    if (!this.settings.candidateHabit) return 0;
    const chars = [...text];
    if (chars.length <= 1 || chars.length !== readings.length) return 0;
    let count = 0;
    for (let i = 0; i < chars.length; i += 1) {
      count += this.habits.chars[readings[i] ?? '']?.[chars[i] ?? ''] ?? 0;
    }
    return count * weight;
  }

  // Conversion uses dictionary phrase/frequency scores; Composer adds habitual
  // preferences separately with lower priority than dictionary phrases.
  scoreForConversion(text: string, reading = '', loose = false): number {
    return this.baseScore(text, reading, loose);
  }

  private baseScore(text: string, reading = '', loose = false): number {
    const raw = text.startsWith('MACRO@') ? text : text;
    const user = this.userFreq.get(text) ?? this.userFreq.get(raw) ?? 0;
    let score = Math.log((this.blendedFreq(text, raw, reading, loose) + 1) / this.totalFreq) + user / 12;
    if (reading && this.data.heterophony[text] === reading) score += 0.35;
    if (loose && !hasTone(reading) && [...text].length === 1 && (this.data.charsExact[reading] ?? []).includes(text)) {
      score += 1.0;
    }
    if (raw.startsWith('MACRO@')) score += 0.8;
    if (this.custom.some((item) => item.text === text)) score += 1.2;
    return score;
  }

  isRare(text: string): boolean {
    return this.big5.size > 0 && isRareText(text, this.big5);
  }


  charLogProb(prev: string, current: string): number {
    return this.charLogProbFor(prev, current, '');
  }

  charLogProbFor(prev: string, current: string, reading: string, loose = false): number {
    const unigram = (this.baseTextFreq(current, current, reading, loose) + 1) / (this.totalChars + this.vocabSize);
    if (!prev) return Math.log(unigram);
    const bigram = this.data.bigram?.[`${prev}\t${current}`] ?? 0;
    const prevCount = this.data.charFreq?.[prev] ?? 0;
    const raw = (bigram + 0.05) / (prevCount + 5);
    const conditional = bigram === 0 ? Math.min(raw, unigram) : raw;
    return Math.log(0.82 * conditional + 0.18 * unigram);
  }

  sequenceScore(prev: string, text: string, readings: string[] = [], loose = false): number {
    let score = 0;
    let cursor = prev;
    let index = 0;
    for (const character of text) {
      score += this.charLogProbFor(cursor, character, readings[index] ?? '', loose);
      cursor = character;
      index += 1;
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
      if (!this.settings.emoji && hasEmoji(text)) continue;
      seen.add(text);
      items.push({ text, reading, score: this.score(raw, reading, loose) });
    }

    if (readings.length === 1) {
      for (const text of this.lookupChars(readings[0] ?? '', loose)) {
        if (seen.has(text)) continue;
        if (!this.settings.emoji && hasEmoji(text)) continue;
        seen.add(text);
        items.push({ text, reading, score: this.score(text, reading, loose) });
      }
    }

    items.sort((a, b) => b.score - a.score || a.text.localeCompare(b.text, 'zh-Hant'));
    if (!this.settings.rareChars && this.big5.size > 0) {
      const common = items.filter((item) => !isRareText(item.text, this.big5));
      const rare = items.filter((item) => isRareText(item.text, this.big5));
      return [...common, ...rare];
    }
    return items;
  }

  phraseFrequency(text: string): number {
    return this.data.freq[text] ?? 0;
  }

  hasPhrase(text: string): boolean {
    this.ensurePhraseIndex();
    return this.phraseTexts.has(text) || this.custom.some((item) => item.text === text);
  }

  associate(seed: string): Candidate[] {
    this.ensurePhraseIndex();
    const seedChars = [...seed];
    if (seedChars.length === 0) return [];
    const head = seedChars[0] ?? '';
    const seen = new Set<string>();
    const items: Candidate[] = [];
    const consider = (text: string, reading: string): void => {
      const chars = [...text];
      if (chars.length <= seedChars.length || !text.startsWith(seed) || seen.has(text)) return;
      if (!/^[\p{Script=Han}]+$/u.test(text)) return;
      if (!this.settings.emoji && hasEmoji(text)) return;
      seen.add(text);
      items.push({ text, reading, score: this.score(text, reading) });
    };
    for (const entry of this.phrasesByHead.get(head) ?? []) consider(entry.text, entry.reading);
    for (const item of this.custom) consider(item.text, item.reading);
    items.sort((a, b) => b.score - a.score || a.text.localeCompare(b.text, 'zh-Hant'));
    if (!this.settings.rareChars && this.big5.size > 0) {
      const common = items.filter((item) => !isRareText(item.text, this.big5));
      const rare = items.filter((item) => isRareText(item.text, this.big5));
      return [...common, ...rare];
    }
    return items;
  }

  private ensurePhraseIndex(): void {
    if (this.phraseIndexReady) return;
    this.phrasesByHead = new Map();
    this.phraseTexts = new Set();
    const add = (raw: string, reading: string): void => {
      const text = raw.startsWith('MACRO@') ? expandMacro(raw) : raw;
      const chars = [...text];
      if (chars.length < 2 || !/^[\p{Script=Han}]+$/u.test(text) || this.phraseTexts.has(text)) return;
      this.phraseTexts.add(text);
      const head = chars[0] ?? '';
      const bucket = this.phrasesByHead.get(head) ?? [];
      bucket.push({ text, reading: reading.replace(/-/g, ' ') });
      this.phrasesByHead.set(head, bucket);
    };
    for (const [reading, texts] of Object.entries(this.data.phrasesExact)) {
      for (const text of texts) add(text, reading);
    }
    this.phraseIndexReady = true;
  }

}

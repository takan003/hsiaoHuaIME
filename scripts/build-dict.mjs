import { execFileSync } from 'node:child_process';
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const vendor = join(root, 'data', 'vendor', 'mcbopomofo');
const extraDir = join(root, 'data', 'extra');
const outDir = join(root, 'data', 'compiled');
const TONE_MARKS = /[ˊˇˋ˙ˉ]/g;

function readLines(name) {
  return readFileSync(join(vendor, name), 'utf8')
    .split(/\r?\n/)
    .map((line) => line.trim())
    .filter((line) => line && !line.startsWith('#'));
}

function readExtraLines(name) {
  const file = join(extraDir, name);
  if (!existsSync(file)) return [];
  return readFileSync(file, 'utf8')
    .split(/\r?\n/)
    .map((text, index) => ({ text: text.trim(), line: index + 1 }))
    .filter((item) => item.text && !item.text.startsWith('#'));
}

function overlayError(name, line, message) {
  throw new Error(`data/extra/${name}:${line}: ${message}`);
}

const removedPhrases = new Set();
for (const { text, line } of readExtraLines('remove.txt')) {
  if (/\s/.test(text)) overlayError('remove.txt', line, '每行只能填一個詞語');
  removedPhrases.add(text);
}

const extraPhrases = [];
for (const { text, line } of readExtraLines('phrases.txt')) {
  const parts = text.split(/\s+/);
  const phrase = parts[0] ?? '';
  const readings = parts.slice(1);
  if (!phrase || readings.length < 2) {
    overlayError('phrases.txt', line, '格式應為「詞語 讀音1 讀音2 ...」，且至少要有兩個音節');
  }
  if (removedPhrases.has(phrase)) continue;
  extraPhrases.push({ phrase, readings });
}

const extraFreq = [];
for (const { text, line } of readExtraLines('phrase.occ.txt')) {
  const match = text.match(/^(.+)\s+(\S+)$/);
  if (!match) overlayError('phrase.occ.txt', line, '格式應為「詞語 次數」');
  const phrase = match[1].trim();
  const rawCount = match[2];
  const count = Number(rawCount);
  if (!phrase || !/^\d+$/.test(rawCount) || !Number.isSafeInteger(count) || count < 0 || count > 0xffffffff) {
    overlayError('phrase.occ.txt', line, '次數必須是 0 到 4294967295 的整數');
  }
  if (removedPhrases.has(phrase)) continue;
  extraFreq.push({ phrase, count });
}

function toneless(reading) {
  return reading.replace(TONE_MARKS, '');
}

function pushUnique(map, key, value) {
  const list = map.get(key);
  if (!list) {
    map.set(key, [value]);
    return;
  }
  if (!list.includes(value)) list.push(value);
}

const charsExact = new Map();
const charsToneless = new Map();
const charReadings = new Map();
for (const line of readLines('BPMFBase.txt')) {
  const [character, reading] = line.split(/\s+/);
  if (!character || !reading) continue;
  pushUnique(charsExact, reading, character);
  pushUnique(charsToneless, toneless(reading), character);
  const readings = charReadings.get(character) ?? [];
  if (!readings.includes(reading)) readings.push(reading);
  charReadings.set(character, readings);
}

const phrasesExact = new Map();
const phrasesToneless = new Map();
const mappingEntries = [];
for (const line of readLines('BPMFMappings.txt')) {
  const parts = line.split(/\s+/);
  const phrase = parts[0];
  const readings = parts.slice(1);
  if (!phrase || readings.length < 2 || removedPhrases.has(phrase)) continue;
  const exact = readings.join('-');
  const loose = readings.map(toneless).join('-');
  pushUnique(phrasesExact, exact, phrase);
  pushUnique(phrasesToneless, loose, phrase);
  mappingEntries.push({ phrase, readings });
}

for (const line of readLines('Symbols.txt')) {
  const parts = line.split(/\s+/);
  const symbol = parts[0];
  const reading = parts[1];
  if (!symbol || !reading || removedPhrases.has(symbol)) continue;
  const syllables = reading.split('-').filter(Boolean);
  if (syllables.length === 1) {
    pushUnique(charsExact, syllables[0], symbol);
    pushUnique(charsToneless, toneless(syllables[0]), symbol);
  } else if (syllables.length > 1) {
    pushUnique(phrasesExact, syllables.join('-'), symbol);
    pushUnique(phrasesToneless, syllables.map(toneless).join('-'), symbol);
  }
}

for (const { phrase, readings } of extraPhrases) {
  pushUnique(phrasesExact, readings.join('-'), phrase);
  pushUnique(phrasesToneless, readings.map(toneless).join('-'), phrase);
}

const freq = {};
for (const line of readLines('phrase.occ')) {
  const idx = line.lastIndexOf(' ');
  if (idx <= 0) continue;
  const phrase = line.slice(0, idx);
  const count = Number(line.slice(idx + 1));
  if (!phrase || removedPhrases.has(phrase) || !Number.isFinite(count)) continue;
  freq[phrase] = count;
}

for (const { phrase, count } of extraFreq) freq[phrase] = count;

const readingEvidence = new Map();
function addReadingEvidence(phrase, readings) {
  const chars = [...phrase];
  if (chars.length !== readings.length) return;
  const weight = Math.max(freq[phrase] ?? 0, 1);
  for (let i = 0; i < chars.length; i += 1) {
    const character = chars[i];
    if (!character || !/^\p{Script=Han}$/u.test(character)) continue;
    const key = `${character}\t${readings[i]}`;
    readingEvidence.set(key, (readingEvidence.get(key) ?? 0) + weight);
  }
}
for (const { phrase, readings } of mappingEntries) addReadingEvidence(phrase, readings);
for (const { phrase, readings } of extraPhrases) addReadingEvidence(phrase, readings);

const charExactFreq = {};
const charBaseFreq = {};
const READING_FREQ_SMOOTHING = 1000;
for (const [character, readings] of charReadings) {
  const total = freq[character] ?? 0;
  if (!total) continue;
  const evidences = readings.map((reading) => readingEvidence.get(`${character}\t${reading}`) ?? 0);
  const bases = new Map();
  for (let i = 0; i < readings.length; i += 1) {
    const base = toneless(readings[i]);
    bases.set(base, (bases.get(base) ?? 0) + evidences[i]);
  }
  const maxBaseEvidence = Math.max(0, ...bases.values());
  const baseFreqs = new Map();
  for (const [base, evidence] of bases) {
    const baseFreq = maxBaseEvidence > 0
      ? Math.round((total * (evidence + READING_FREQ_SMOOTHING)) / (maxBaseEvidence + READING_FREQ_SMOOTHING))
      : Math.round(total / bases.size);
    baseFreqs.set(base, baseFreq);
    charBaseFreq[`${character}\t${base}`] = baseFreq;
  }
  for (let i = 0; i < readings.length; i += 1) {
    const reading = readings[i];
    const base = toneless(reading);
    const baseEvidence = bases.get(base) ?? 0;
    const baseFreq = baseFreqs.get(base) ?? 0;
    const exactFreq = Math.round(
      (baseFreq * (evidences[i] + READING_FREQ_SMOOTHING)) / (baseEvidence + READING_FREQ_SMOOTHING),
    );
    charExactFreq[`${character}\t${reading}`] = exactFreq;
  }
}

const heterophony = {};
for (const line of readLines('heterophony1.list')) {
  const [character, reading] = line.split(/\s+/);
  if (character && reading) heterophony[character] = reading;
}

const charFreq = {};
const bigram = {};

function addChar(character, count) {
  if (!character) return;
  charFreq[character] = (charFreq[character] ?? 0) + count;
}

function addBigram(left, right, count) {
  if (!left || !right) return;
  const key = `${left}\t${right}`;
  bigram[key] = (bigram[key] ?? 0) + count;
}

function addPhraseLm(phrase, count) {
  const chars = [...phrase];
  for (let i = 0; i < chars.length; i += 1) {
    addChar(chars[i], count);
    if (i > 0) addBigram(chars[i - 1], chars[i], count);
  }
}

for (const line of readLines('BPMFBase.txt')) {
  const [character] = line.split(/\s+/);
  if (!character) continue;
  addPhraseLm(character, Math.max(freq[character] ?? 0, 1));
}

for (const line of readLines('BPMFMappings.txt')) {
  const phrase = line.split(/\s+/)[0];
  if (!phrase || removedPhrases.has(phrase)) continue;
  addPhraseLm(phrase, Math.max(freq[phrase] ?? 0, 1));
}

for (const { phrase } of extraPhrases) {
  addPhraseLm(phrase, Math.max(freq[phrase] ?? 0, 1));
}

function big5Han() {
  const script = `
$enc = [Text.Encoding]::GetEncoding(950, [Text.EncoderFallback]::ExceptionFallback, [Text.DecoderFallback]::ExceptionFallback)
$ranges = @(@(0x3400,0x4DBF), @(0x4E00,0x9FFF), @(0xF900,0xFAFF), @(0x20000,0x2FA1F), @(0x30000,0x3347F))
$sb = New-Object System.Text.StringBuilder
foreach ($range in $ranges) {
  for ($cp = $range[0]; $cp -le $range[1]; $cp++) {
    try {
      $text = [char]::ConvertFromUtf32($cp)
      [void]$enc.GetBytes($text)
      [void]$sb.Append($text)
    } catch {}
  }
}
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
[Console]::Out.Write($sb.ToString())
`;
  return execFileSync('powershell', ['-NoProfile', '-Command', script], { encoding: 'utf8', maxBuffer: 20 * 1024 * 1024 });
}

const dict = {
  version: 2,
  source: 'McBopomofo BPMFBase/BPMFMappings/phrase.occ/Symbols/heterophony1 + hsiaoHua data/extra',
  charsExact: Object.fromEntries(charsExact),
  charsToneless: Object.fromEntries(charsToneless),
  phrasesExact: Object.fromEntries(phrasesExact),
  phrasesToneless: Object.fromEntries(phrasesToneless),
  freq,
  charExactFreq,
  charBaseFreq,
  heterophony,
  charFreq,
  bigram,
  big5Han: big5Han(),
};

mkdirSync(outDir, { recursive: true });
writeFileSync(join(outDir, 'dict.json'), JSON.stringify(dict));
console.log(
  `compiled dict: ${charsExact.size} readings, ${phrasesExact.size} phrase keys, ${Object.keys(freq).length} frequencies`,
);
console.log(
  `hsiaoHua overlay: ${extraPhrases.length} phrases added, ${extraFreq.length} frequencies set, ${removedPhrases.size} phrases removed`,
);

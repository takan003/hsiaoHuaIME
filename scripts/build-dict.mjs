import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const vendor = join(root, 'data', 'vendor', 'mcbopomofo');
const outDir = join(root, 'data', 'compiled');
const TONE_MARKS = /[ˊˇˋ˙ˉ]/g;

function readLines(name) {
  return readFileSync(join(vendor, name), 'utf8')
    .split(/\r?\n/)
    .map((line) => line.trim())
    .filter((line) => line && !line.startsWith('#'));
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
for (const line of readLines('BPMFBase.txt')) {
  const [character, reading] = line.split(/\s+/);
  if (!character || !reading) continue;
  pushUnique(charsExact, reading, character);
  pushUnique(charsToneless, toneless(reading), character);
}

const phrasesExact = new Map();
const phrasesToneless = new Map();
for (const line of readLines('BPMFMappings.txt')) {
  const parts = line.split(/\s+/);
  const phrase = parts[0];
  const readings = parts.slice(1);
  if (!phrase || readings.length < 2) continue;
  const exact = readings.join('-');
  const loose = readings.map(toneless).join('-');
  pushUnique(phrasesExact, exact, phrase);
  pushUnique(phrasesToneless, loose, phrase);
}

for (const line of readLines('Symbols.txt')) {
  const parts = line.split(/\s+/);
  const symbol = parts[0];
  const reading = parts[1];
  if (!symbol || !reading) continue;
  const syllables = reading.split('-').filter(Boolean);
  if (syllables.length === 1) {
    pushUnique(charsExact, syllables[0], symbol);
    pushUnique(charsToneless, toneless(syllables[0]), symbol);
  } else if (syllables.length > 1) {
    pushUnique(phrasesExact, syllables.join('-'), symbol);
    pushUnique(phrasesToneless, syllables.map(toneless).join('-'), symbol);
  }
}

const freq = {};
for (const line of readLines('phrase.occ')) {
  const idx = line.lastIndexOf(' ');
  if (idx <= 0) continue;
  const phrase = line.slice(0, idx);
  const count = Number(line.slice(idx + 1));
  if (!phrase || !Number.isFinite(count)) continue;
  freq[phrase] = count;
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
  if (!phrase) continue;
  addPhraseLm(phrase, Math.max(freq[phrase] ?? 0, 1));
}

const dict = {
  version: 2,
  source: 'McBopomofo BPMFBase/BPMFMappings/phrase.occ/Symbols/heterophony1',
  charsExact: Object.fromEntries(charsExact),
  charsToneless: Object.fromEntries(charsToneless),
  phrasesExact: Object.fromEntries(phrasesExact),
  phrasesToneless: Object.fromEntries(phrasesToneless),
  freq,
  heterophony,
  charFreq,
  bigram,
};

mkdirSync(outDir, { recursive: true });
writeFileSync(join(outDir, 'dict.json'), JSON.stringify(dict));
console.log(
  `compiled dict: ${charsExact.size} readings, ${phrasesExact.size} phrase keys, ${Object.keys(freq).length} frequencies`,
);

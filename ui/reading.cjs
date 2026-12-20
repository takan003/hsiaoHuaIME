const fs = require('fs');
const path = require('path');

let cache = null;

function vendorFile(name) {
  const staged = path.join(__dirname, name);
  if (fs.existsSync(staged)) return staged;
  return path.join(__dirname, '..', 'data', 'vendor', 'mcbopomofo', name);
}

function readLines(name) {
  return fs.readFileSync(vendorFile(name), 'utf8')
    .split(/\r?\n/)
    .map((line) => line.trim())
    .filter((line) => line && !line.startsWith('#'));
}

function loadFreq() {
  const freq = new Map();
  for (const line of readLines('phrase.occ')) {
    const idx = line.lastIndexOf(' ');
    if (idx <= 0) continue;
    const phrase = line.slice(0, idx);
    const count = Number(line.slice(idx + 1));
    if (phrase && Number.isFinite(count)) freq.set(phrase, count);
  }
  return freq;
}

function loadDictionary() {
  if (cache) return cache;
  const freq = loadFreq();
  const phrases = new Map();
  for (const line of readLines('BPMFMappings.txt')) {
    const parts = line.split(/\s+/);
    const text = parts[0];
    const reading = parts.slice(1).join(' ');
    if (!text || !reading || [...text].length < 2) continue;
    const list = phrases.get(text) ?? [];
    if (!list.includes(reading)) list.push(reading);
    phrases.set(text, list);
  }
  const chars = new Map();
  for (const line of readLines('BPMFBase.txt')) {
    const [character, reading] = line.split(/\s+/);
    if (!character || !reading || [...character].length !== 1) continue;
    const list = chars.get(character) ?? [];
    if (!list.includes(reading)) list.push(reading);
    chars.set(character, list);
  }
  const hetero = new Map();
  for (const line of readLines('heterophony1.list')) {
    const [character, reading] = line.split(/\s+/);
    if (character && reading) hetero.set(character, reading);
  }
  cache = { freq, phrases, chars, hetero };
  return cache;
}

function bestPhraseReading(text) {
  const dict = loadDictionary();
  const readings = dict.phrases.get(text);
  if (!readings?.length) return '';
  if (readings.length === 1) return readings[0];
  const preferred = charsPreferredPhrase(text, readings);
  return preferred || readings[0];
}

function charsPreferredPhrase(text, readings) {
  const chars = [...text];
  const built = chars.map((character) => bestCharReading(character)).join(' ');
  return readings.includes(built) ? built : '';
}

function bestCharReading(character) {
  const dict = loadDictionary();
  const readings = dict.chars.get(character) ?? [];
  if (!readings.length) return '';
  const preferred = dict.hetero.get(character);
  if (preferred && readings.includes(preferred)) return preferred;
  if (readings.length === 1) return readings[0];
  return readings[0];
}

function guessReading(input) {
  const text = String(input ?? '').trim();
  if (!text) return '';
  const chars = [...text];
  if (chars.some((character) => !/^[\p{Script=Han}]$/u.test(character))) return '';
  const whole = bestPhraseReading(text);
  if (whole) return whole;

  const parts = [];
  let index = 0;
  while (index < chars.length) {
    let matched = '';
    let length = 0;
    for (let size = Math.min(8, chars.length - index); size >= 2; size -= 1) {
      const piece = chars.slice(index, index + size).join('');
      const reading = bestPhraseReading(piece);
      if (!reading) continue;
      matched = reading;
      length = size;
      break;
    }
    if (matched) {
      parts.push(matched);
      index += length;
      continue;
    }
    const reading = bestCharReading(chars[index]);
    if (!reading) return '';
    parts.push(reading);
    index += 1;
  }
  return parts.join(' ');
}

module.exports = { guessReading };

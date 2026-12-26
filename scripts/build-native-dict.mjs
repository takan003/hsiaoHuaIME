import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const compiled = join(root, 'data', 'compiled');
const dict = JSON.parse(readFileSync(join(compiled, 'dict.json'), 'utf8'));

function u16(value) {
  if (value < 0 || value > 0xffff) throw new Error(`u16 overflow: ${value}`);
  const buf = Buffer.alloc(2);
  buf.writeUInt16LE(value);
  return buf;
}

function u32(value) {
  if (!Number.isFinite(value) || value < 0 || value > 0xffffffff) {
    throw new Error(`u32 overflow: ${value}`);
  }
  const buf = Buffer.alloc(4);
  buf.writeUInt32LE(value >>> 0);
  return buf;
}

function str(value) {
  const bytes = Buffer.from(String(value), 'utf8');
  return Buffer.concat([u16(bytes.length), bytes]);
}

function writeListMap(map) {
  const entries = Object.entries(map);
  const parts = [u32(entries.length)];
  for (const [key, values] of entries) {
    parts.push(str(key), u16(values.length));
    for (const value of values) parts.push(str(value));
  }
  return Buffer.concat(parts);
}

function writeFreqMap(map) {
  const entries = Object.entries(map);
  const parts = [u32(entries.length)];
  for (const [key, value] of entries) parts.push(str(key), u32(value));
  return Buffer.concat(parts);
}

function writeStringMap(map) {
  const entries = Object.entries(map);
  const parts = [u32(entries.length)];
  for (const [key, value] of entries) parts.push(str(key), str(value));
  return Buffer.concat(parts);
}

const body = Buffer.concat([
  Buffer.from('WYNGDICT', 'ascii'),
  u32(2),
  writeListMap(dict.charsExact),
  writeListMap(dict.charsToneless),
  writeListMap(dict.phrasesExact),
  writeListMap(dict.phrasesToneless),
  writeFreqMap(dict.freq),
  writeFreqMap(dict.charFreq ?? {}),
  writeFreqMap(dict.bigram ?? {}),
  writeStringMap(dict.heterophony ?? {}),
  writeFreqMap(dict.charExactFreq ?? {}),
  writeFreqMap(dict.charBaseFreq ?? {}),
]);

mkdirSync(compiled, { recursive: true });
const out = join(compiled, 'dict.bin');
writeFileSync(out, body);
console.log(`compiled native dict: ${body.length} bytes`);

const fs = require('fs');

function parsePhraseOcc(text) {
  const freq = new Map();
  for (const line of String(text).split(/\r?\n/)) {
    const trimmed = line.trim();
    if (!trimmed || trimmed.startsWith('#')) continue;
    const idx = trimmed.lastIndexOf(' ');
    if (idx <= 0) continue;
    const phrase = trimmed.slice(0, idx);
    const count = Number(trimmed.slice(idx + 1));
    if (!phrase || !Number.isFinite(count) || count < 0) continue;
    freq.set(phrase, count);
  }
  return freq;
}

function readBaseFreq(filePath) {
  return parsePhraseOcc(fs.readFileSync(filePath, 'utf8'));
}

function normalizeAdded(added) {
  const out = {};
  if (!added || typeof added !== 'object') return out;
  for (const [phrase, value] of Object.entries(added)) {
    const count = Number(value);
    if (!phrase || !Number.isFinite(count) || count <= 0) continue;
    out[phrase] = Math.floor(count);
  }
  return out;
}

function mergePersonal(base, added) {
  const merged = new Map(base);
  for (const [phrase, count] of Object.entries(normalizeAdded(added))) {
    merged.set(phrase, (merged.get(phrase) || 0) + count);
  }
  return merged;
}

function mergeHigher(current, imported) {
  const merged = new Map(current);
  for (const [phrase, count] of imported) {
    const previous = merged.get(phrase);
    if (previous == null || count > previous) merged.set(phrase, count);
  }
  return merged;
}

function deltasFromPersonal(base, personal) {
  const added = {};
  for (const [phrase, count] of personal) {
    const extra = count - (base.get(phrase) || 0);
    if (extra > 0) added[phrase] = extra;
  }
  return added;
}

function formatPersonal(merged) {
  const lines = [
    '# 小花輸入法個人詞頻',
    '# 基底：McBopomofo phrase.occ',
    '# MIT License, Copyright (c) 2011-2026 Mengjuei Hsieh et al.',
  ];
  const phrases = [...merged.keys()].sort((a, b) => a.localeCompare(b, 'zh-Hant'));
  for (const phrase of phrases) lines.push(`${phrase} ${merged.get(phrase)}`);
  return `${lines.join('\n')}\n`;
}

function summarizeAdded(added) {
  const clean = normalizeAdded(added);
  const words = Object.keys(clean).length;
  const uses = Object.values(clean).reduce((sum, count) => sum + count, 0);
  return { words, uses };
}

module.exports = {
  parsePhraseOcc,
  readBaseFreq,
  normalizeAdded,
  mergePersonal,
  mergeHigher,
  deltasFromPersonal,
  formatPersonal,
  summarizeAdded,
};

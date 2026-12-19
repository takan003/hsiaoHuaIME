import { readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { Dictionary } from './dictionary.js';
import type { DictionaryData } from './types.js';

export function compiledDictPath(): string {
  const here = dirname(fileURLToPath(import.meta.url));
  return join(here, '..', '..', '..', 'data', 'compiled', 'dict.json');
}

export function loadDictionaryFromDisk(path = compiledDictPath()): Dictionary {
  const data = JSON.parse(readFileSync(path, 'utf8')) as DictionaryData;
  return new Dictionary(data);
}

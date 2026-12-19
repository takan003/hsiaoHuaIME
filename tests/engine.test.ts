import assert from 'node:assert/strict';
import test from 'node:test';
import { Composer } from '../src/engine/composer.js';
import { loadDictionaryFromDisk } from '../src/engine/load-node.js';
import { mapKey } from '../src/engine/layout.js';
import { SyllableBuilder } from '../src/engine/bopomofo.js';

const dict = loadDictionaryFromDisk();

function type(composer: Composer, keys: string[]): string {
  let committed = '';
  for (const key of keys) {
    const state = composer.handleKey({ key });
    committed += state.commit;
  }
  return committed;
}

test('daqian layout maps zhuyin keys', () => {
  assert.equal(mapKey('daqian', 's'), 'ㄋ');
  assert.equal(mapKey('daqian', 'u'), 'ㄧ');
  assert.equal(mapKey('daqian', '3'), 'ˇ');
  assert.equal(mapKey('daqian', 'c'), 'ㄏ');
  assert.equal(mapKey('daqian', 'l'), 'ㄠ');
});

test('syllable builder accepts free-order zhuyin', () => {
  const builder = new SyllableBuilder();
  assert.equal(builder.accept('ㄧ'), true);
  assert.equal(builder.accept('ㄋ'), true);
  assert.equal(builder.accept('ˇ'), true);
  assert.equal(builder.reading, 'ㄋㄧˇ');
});

test('converts 你好 with tones', () => {
  const composer = new Composer(dict);
  type(composer, ['s', 'u', '3', 'c', 'l', '3']);
  const state = composer.getState();
  assert.equal(state.converted, '你好');
  const committed = composer.handleKey({ key: 'Enter' });
  assert.equal(committed.commit, '你好');
});

test('tone-optional conversion still reaches 你好', () => {
  const composer = new Composer(dict);
  type(composer, ['s', 'u', 'c', 'l']);
  composer.handleKey({ key: ' ' });
  const state = composer.getState();
  assert.equal(state.converted, '你好');
});

test('shift tap toggles English mode', () => {
  const composer = new Composer(dict);
  composer.handleKey({ key: 'Shift', shift: true });
  const state = composer.handleKeyUp({ key: 'Shift' });
  assert.equal(state.mode, 'en');
  const typed = composer.handleKey({ key: 'a' });
  assert.equal(typed.commit, 'a');
});

test('shift letter outputs English immediately', () => {
  const composer = new Composer(dict);
  const state = composer.handleKey({ key: 'A', shift: true });
  assert.equal(state.commit, 'A');
});

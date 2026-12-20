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
  assert.equal(state.composing, false);
});

test('looks backward and forward so 常用詞語 is not 詞與', () => {
  const composer = new Composer(dict);
  type(composer, ['t', ';', '6', 'm', '/', '4', 'h', '6', 'm', '3']);
  assert.equal(composer.getState().converted, '常用詞語');
});

test('keeps 與 when the right context needs it', () => {
  const composer = new Composer(dict);
  type(composer, ['e', 'j', '0', 'm', '6']);
  assert.equal(composer.getState().converted, '關於');
});

test('backspace deletes converted characters instead of restoring zhuyin', () => {
  const composer = new Composer(dict);
  type(composer, ['s', 'u', '3', 'c', 'l', '3']);
  assert.equal(composer.getState().converted, '你好');
  composer.handleKey({ key: 'Backspace' });
  const afterOne = composer.getState();
  assert.equal(afterOne.converted, '你');
  assert.equal(afterOne.preedit, '');
  composer.handleKey({ key: 'Backspace' });
  assert.equal(composer.getState().composition, '');
});

test('backspace deletes an unfinished zhuyin syllable before converted characters', () => {
  const composer = new Composer(dict);
  type(composer, ['s', 'u', '3', 'c']);
  assert.equal(composer.getState().converted, '你');
  assert.notEqual(composer.getState().preedit, '');
  composer.handleKey({ key: 'Backspace' });
  const afterSymbol = composer.getState();
  assert.equal(afterSymbol.converted, '你');
  assert.equal(afterSymbol.preedit, '');
  composer.handleKey({ key: 'Backspace' });
  assert.equal(composer.getState().composition, '');
});

test('shift backspace deletes the converted character', () => {
  const composer = new Composer(dict);
  type(composer, ['s', 'u', '3', 'c', 'l', '3']);
  assert.equal(composer.getState().converted, '你好');
  composer.handleKey({ key: 'Backspace', shift: true });
  const state = composer.getState();
  assert.equal(state.converted, '你');
  assert.equal(state.preedit, '');
});

test('releasing shift after shift backspace keeps Chinese mode', () => {
  const composer = new Composer(dict);
  type(composer, ['s', 'u', '3']);
  composer.handleKey({ key: 'Shift', shift: true });
  composer.handleKey({ key: 'Backspace', shift: true });
  composer.handleKey({ key: 'Shift', shift: true });
  const state = composer.handleKeyUp({ key: 'Shift' });
  assert.equal(state.mode, 'zh');
  assert.equal(state.commit, '');
  assert.equal(state.composition, '');
});

test('ctrl comma stays inside the composition', () => {
  const composer = new Composer(dict);
  type(composer, ['s', 'u', '3']);
  const marked = composer.handleKey({ key: ',', ctrl: true });
  assert.equal(marked.commit, '');
  assert.equal(marked.composing, true);
  assert.equal(marked.composition, '你，');
  type(composer, ['c', 'l', '3']);
  assert.equal(composer.getState().composition, '你，好');
});

test('ctrl L inserts a fullwidth colon', () => {
  const composer = new Composer(dict);
  type(composer, ['s', 'u', '3']);
  const marked = composer.handleKey({ key: 'l', ctrl: true });
  assert.equal(marked.commit, '');
  assert.equal(marked.composing, true);
  assert.equal(marked.composition, '你：');
  type(composer, ['c', 'l', '3']);
  assert.equal(composer.getState().composition, '你：好');
  const idle = new Composer(dict);
  const committed = idle.handleKey({ key: 'L', ctrl: true });
  assert.equal(committed.commit, '：');
});

test('shift letter stays inside the composition', () => {
  const composer = new Composer(dict);
  type(composer, ['s', 'u', '3']);
  const mixed = composer.handleKey({ key: 'A', shift: true });
  assert.equal(mixed.commit, '');
  assert.equal(mixed.composition, '你A');
  type(composer, ['c', 'l', '3']);
  const state = composer.handleKey({ key: 'Enter' });
  assert.equal(state.commit, '你A好');
});

test('shift mode switch keeps the composition for mixed English', () => {
  const composer = new Composer(dict);
  type(composer, ['s', 'u', '3']);
  composer.handleKey({ key: 'Shift', shift: true });
  const english = composer.handleKeyUp({ key: 'Shift' });
  assert.equal(english.commit, '');
  assert.equal(english.mode, 'en');
  assert.equal(english.composition, '你');
  const mixed = composer.handleKey({ key: 'a' });
  assert.equal(mixed.commit, '');
  assert.equal(mixed.composition, '你a');
  composer.handleKey({ key: 'Shift', shift: true });
  const chinese = composer.handleKeyUp({ key: 'Shift' });
  assert.equal(chinese.mode, 'zh');
  assert.equal(chinese.commit, '');
  assert.equal(chinese.composition, '你a');
  type(composer, ['c', 'l', '3']);
  const committed = composer.handleKey({ key: 'Enter' });
  assert.equal(committed.commit, '你a好');
});

test('inserts a literal number in the middle of composition', () => {
  const composer = new Composer(dict);
  type(composer, ['s', 'u', '3', 'c', 'l', '3']);
  assert.equal(composer.getState().composition, '你好');
  composer.handleKey({ key: 'ArrowLeft' });
  composer.handleKey({ key: '1', literal: true });
  assert.equal(composer.getState().composition, '你1好');
});

test('candidate selection uses the character after the caret', () => {
  const composer = new Composer(dict);
  type(composer, ['s', 'u', '3', 'c', 'l', '3']);
  composer.handleKey({ key: 'ArrowDown' });
  assert.equal(composer.getState().targetText, '好');
  composer.handleKey({ key: 'Escape' });
  composer.handleKey({ key: 'ArrowLeft' });
  composer.handleKey({ key: 'ArrowDown' });
  assert.equal(composer.getState().targetText, '好');
  composer.handleKey({ key: 'Escape' });
  composer.handleKey({ key: 'ArrowLeft' });
  composer.handleKey({ key: 'ArrowDown' });
  const state = composer.getState();
  assert.equal(state.candidatesOpen, true);
  assert.equal(state.targetText, '你');
});

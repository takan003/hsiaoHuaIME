import assert from 'node:assert/strict';
import test from 'node:test';
import { Composer } from '../src/engine/composer.js';
import { Dictionary } from '../src/engine/dictionary.js';
import { loadDictionaryFromDisk } from '../src/engine/load-node.js';
import { mapKey } from '../src/engine/layout.js';
import { DEFAULT_SETTINGS, emptyHabits, normalizeChord } from '../src/engine/settings.js';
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

test('marked tones reject characters with a different tone', () => {
  const composer = new Composer(dict);
  type(composer, ['f', 'u', '/', '3', 'r', 'u', ',', '3', 'v', 'u', ' ']);
  const state = composer.getState();
  assert.equal(state.syllables[0]?.reading, 'ㄑㄧㄥˇ');
  assert.equal(state.syllables[1]?.reading, 'ㄐㄧㄝˇ');
  assert.notEqual(state.converted, '清潔西');
  const chars = [...state.converted];
  assert.equal(dict.lookupChars('ㄑㄧㄥˇ').includes(chars[0] ?? ''), true);
  assert.equal(dict.lookupChars('ㄐㄧㄝˇ').includes(chars[1] ?? ''), true);
  assert.equal(dict.lookupChars('ㄒㄧ').includes(chars[2] ?? ''), true);
});

test('bare tone keys commit the tone mark', () => {
  const composer = new Composer(dict);
  assert.equal(composer.handleKey({ key: '3' }).commit, 'ˇ');
  assert.equal(composer.handleKey({ key: '6' }).commit, 'ˊ');
  assert.equal(composer.handleKey({ key: '4' }).commit, 'ˋ');
  assert.equal(composer.handleKey({ key: '7' }).commit, '˙');
  type(composer, ['s', 'u', '3']);
  composer.handleKey({ key: '3' });
  assert.equal(composer.getState().composition, '你ˇ');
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

test('delete removes the character after the caret and stays gone', () => {
  const composer = new Composer(dict);
  type(composer, ['s', 'u', '3', 'c', 'l', '3']);
  assert.equal(composer.getState().converted, '你好');
  composer.handleKey({ key: 'Home' });
  composer.handleKey({ key: 'Delete' });
  const afterDelete = composer.getState();
  assert.equal(afterDelete.converted, '好');
  assert.equal(afterDelete.composition, '好');
  composer.handleKey({ key: 'Delete' });
  assert.equal(composer.getState().composition, '');
});

test('delete at the end of the composition leaves the text unchanged', () => {
  const composer = new Composer(dict);
  type(composer, ['s', 'u', '3']);
  composer.handleKey({ key: 'Delete' });
  assert.equal(composer.getState().converted, '你');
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

test('ctrl backspace restores zhuyin and then deletes symbols', () => {
  const composer = new Composer(dict);
  type(composer, ['s', 'u', '3']);
  assert.equal(composer.getState().converted, '你');
  composer.handleKey({ key: 'Backspace', ctrl: true });
  const restored = composer.getState();
  assert.equal(restored.converted, '');
  assert.equal(restored.preedit, 'ㄋㄧˇ');
  composer.handleKey({ key: 'Backspace', ctrl: true });
  assert.equal(composer.getState().preedit, 'ㄋㄧˉ');
});

test('ctrl down restores every converted character to the typed zhuyin', () => {
  const composer = new Composer(dict);
  type(composer, ['s', 'u', '3', 'c', 'l', '3']);
  assert.equal(composer.getState().composition, '你好');
  const restored = composer.handleKey({ key: 'ArrowDown', ctrl: true });
  assert.equal(restored.composition, 'ㄋㄧˇㄏㄠˇ');
  assert.equal(restored.converted, 'ㄋㄧˇㄏㄠˇ');
  assert.equal(restored.commit, '');
  const committed = composer.handleKey({ key: 'Enter' });
  assert.equal(committed.commit, 'ㄋㄧˇㄏㄠˇ');
});

test('ctrl down keeps punctuation and restores surrounding zhuyin', () => {
  const composer = new Composer(dict);
  type(composer, ['s', 'u', '3']);
  composer.handleKey({ key: ',', ctrl: true });
  type(composer, ['c', 'l', '3']);
  assert.equal(composer.getState().composition, '你，好');
  const restored = composer.handleKey({ key: 'ArrowDown', ctrl: true });
  assert.equal(restored.composition, 'ㄋㄧˇ，ㄏㄠˇ');
});

test('shift space toggles fullwidth letters', () => {
  const composer = new Composer(dict);
  const toggled = composer.handleKey({ key: ' ', shift: true });
  assert.equal(toggled.fullWidth, true);
  composer.handleKey({ key: 'Shift', shift: true });
  composer.handleKeyUp({ key: 'Shift' });
  const typed = composer.handleKey({ key: 'a' });
  assert.equal(typed.commit, 'ａ');
  composer.handleKey({ key: ' ', shift: true });
  const half = composer.handleKey({ key: 'b' });
  assert.equal(half.commit, 'b');
  assert.equal(half.fullWidth, false);
});

test('shift punctuation hotkey matches the unshifted key', () => {
  assert.equal(normalizeChord('Shift+<'), 'Shift+,');
  assert.equal(normalizeChord('Shift+:'), 'Shift+;');
  const composer = new Composer(dict);
  composer.configure({
    ...DEFAULT_SETTINGS,
    symbolHotkeys: [{ chord: 'Shift+<', symbol: '，' }],
  }, { chars: {}, phrases: {}, custom: {} }, []);
  const state = composer.handleKey({ key: '<', shift: true });
  assert.equal(state.commit, '，');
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

test('custom symbol hotkey inserts the chosen symbol', () => {
  const composer = new Composer(dict);
  composer.configure({
    ...DEFAULT_SETTINGS,
    hotkeys: {
      toggleMode: 'Shift',
      openCandidates: 'ArrowDown',
      punctuationMenu: '`',
      restoreZhuyin: 'Ctrl+Backspace',
      restoreAllZhuyin: 'Ctrl+ArrowDown',
      fullWidth: 'Shift+Space',
    },
    symbolHotkeys: [{ chord: 'Ctrl+9', symbol: '★' }],
  }, { chars: {}, phrases: {}, custom: {} }, []);
  const state = composer.handleKey({ key: '9', ctrl: true });
  assert.equal(state.commit, '★');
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

test('ctrl ] inserts a closing quote', () => {
  const composer = new Composer(dict);
  const marked = composer.handleKey({ key: ']', ctrl: true });
  assert.equal(marked.commit, '」');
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

test('literal numpad symbols stay inside the composition', () => {
  const composer = new Composer(dict);
  type(composer, ['s', 'u', '3']);
  composer.handleKey({ key: '.', literal: true });
  composer.handleKey({ key: '*', literal: true });
  composer.handleKey({ key: '+', literal: true });
  composer.handleKey({ key: '-', literal: true });
  composer.handleKey({ key: '/', literal: true });
  const state = composer.getState();
  assert.equal(state.commit, '');
  assert.equal(state.composing, true);
  assert.equal(state.composition, '你.*+-/');
});

test('home moves to the first character so it can be reselected', () => {
  const composer = new Composer(dict);
  type(composer, ['s', 'u', '3', 'c', 'l', '3']);
  composer.handleKey({ key: 'Home' });
  const moved = composer.getState();
  assert.equal(moved.caret, 0);
  assert.equal(moved.composition, '你好');
  composer.handleKey({ key: 'ArrowDown' });
  const opened = composer.getState();
  assert.equal(opened.candidatesOpen, true);
  assert.equal(opened.targetText, '你');
  composer.handleKey({ key: 'End' });
  assert.equal(composer.getState().caret, 2);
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

test('candidate list pages past the first ten homophones', () => {
  const composer = new Composer(dict);
  composer.handleKey({ key: 'u' });
  composer.handleKey({ key: 'ArrowDown' });
  const opened = composer.getState();
  assert.equal(opened.candidatesOpen, true);
  assert.ok(opened.candidates.length > 10);
  const eleventh = opened.candidates[10]?.text;
  assert.ok(eleventh);
  composer.handleKey({ key: 'PageDown' });
  const paged = composer.getState();
  assert.equal(paged.candidatesOpen, true);
  assert.equal(paged.candidateIndex, 10);
  composer.handleKey({ key: '1' });
  assert.equal(composer.getState().composition, eleventh);
});

test('arrow keys move across candidate pages at the edges', () => {
  const composer = new Composer(dict);
  composer.handleKey({ key: 'u' });
  composer.handleKey({ key: 'ArrowDown' });
  const opened = composer.getState();
  const total = opened.candidates.length;
  assert.ok(total > 10);
  assert.equal(opened.candidateIndex, 0);
  composer.handleKey({ key: 'ArrowDown' });
  assert.equal(composer.getState().candidatesOpen, true);
  assert.equal(composer.getState().candidateIndex, 1);
  composer.handleKey({ key: 'ArrowUp' });
  assert.equal(composer.getState().candidateIndex, 0);
  composer.handleKey({ key: 'ArrowUp' });
  assert.equal(composer.getState().candidateIndex, total - 1);
  composer.handleKey({ key: 'ArrowDown' });
  assert.equal(composer.getState().candidateIndex, 0);
  for (let i = 0; i < 9; i += 1) composer.handleKey({ key: 'ArrowDown' });
  assert.equal(composer.getState().candidateIndex, 9);
  const eleventh = composer.getState().candidates[10]?.text;
  composer.handleKey({ key: 'ArrowDown' });
  assert.equal(composer.getState().candidateIndex, 10);
  composer.handleKey({ key: 'ArrowUp' });
  assert.equal(composer.getState().candidateIndex, 9);
  composer.handleKey({ key: 'ArrowDown' });
  composer.handleKey({ key: 'Enter' });
  assert.equal(composer.getState().composition, eleventh);
});

test('left and right arrows turn candidate pages', () => {
  const composer = new Composer(dict);
  composer.handleKey({ key: 'u' });
  composer.handleKey({ key: 'ArrowDown' });
  assert.equal(composer.getState().candidateIndex, 0);
  composer.handleKey({ key: 'ArrowRight' });
  assert.equal(composer.getState().candidatesOpen, true);
  assert.equal(composer.getState().candidateIndex, 10);
  composer.handleKey({ key: 'ArrowLeft' });
  assert.equal(composer.getState().candidateIndex, 0);
});

test('emoji candidates stay inside the composition', () => {
  const composer = new Composer(dict);
  for (const key of ['1', 'j', '4']) composer.handleKey({ key });
  composer.handleKey({ key: 'ArrowDown' });
  const opened = composer.getState();
  const simple = opened.candidates.findIndex((item) => item.text === '🤞');
  assert.ok(simple >= 0);
  composer.chooseCandidate(simple);
  assert.equal(composer.getState().composition, '🤞');
  assert.equal(composer.getState().commit, '');

  const joined = new Composer(dict);
  for (const key of ['1', 'j', '4']) joined.handleKey({ key });
  joined.handleKey({ key: 'ArrowDown' });
  const zwj = joined.getState().candidates.findIndex((item) => item.text === '🙅‍♀️');
  assert.ok(zwj >= 0);
  joined.chooseCandidate(zwj);
  assert.equal(joined.getState().composition, '🙅‍♀️');
  assert.equal(joined.getState().commit, '');
});

test('punctuation list can page to symbols after the first ten', () => {
  const composer = new Composer(dict);
  composer.handleKey({ key: '`' });
  const opened = composer.getState();
  assert.ok(opened.candidates.length > 10);
  const eleventh = opened.candidates[10]?.text;
  composer.handleKey({ key: 'PageDown' });
  const committed = composer.handleKey({ key: '1' });
  assert.equal(committed.commit, eleventh);
});

test('alternate layouts type the same syllable', () => {
  assert.equal(mapKey('eten', 'n'), 'ㄋ');
  assert.equal(mapKey('eten', 'e'), 'ㄧ');
  assert.equal(mapKey('jingye', 'd'), 'ㄋ');
  assert.equal(mapKey('jingye', '-'), 'ㄧ');
  assert.equal(mapKey('hsu', 'n'), 'ㄋ');
  assert.equal(mapKey('hsu', 'e', { initial: 'ㄋ', medial: '', final: '', tone: '' }), 'ㄧ');

  const eten = new Composer(dict);
  eten.configure({ ...DEFAULT_SETTINGS, layout: 'eten' }, emptyHabits(), []);
  for (const key of ['n', 'e', '3']) eten.handleKey({ key });
  assert.equal(eten.getState().composition, '你');

  const jingye = new Composer(dict);
  jingye.configure({ ...DEFAULT_SETTINGS, layout: 'jingye' }, emptyHabits(), []);
  for (const key of ['d', '-', 'a']) jingye.handleKey({ key });
  assert.equal(jingye.getState().composition, '你');

  const hsu = new Composer(dict);
  hsu.configure({ ...DEFAULT_SETTINGS, layout: 'hsu' }, emptyHabits(), []);
  for (const key of ['n', 'e', 'f']) hsu.handleKey({ key });
  assert.equal(hsu.getState().composition, '你');
});

test('emoji and rare characters follow candidate settings', () => {
  const hidden = new Composer(dict);
  hidden.configure({ ...DEFAULT_SETTINGS, emoji: false }, emptyHabits(), []);
  for (const key of ['1', 'j', '4']) hidden.handleKey({ key });
  hidden.handleKey({ key: 'ArrowDown' });
  assert.equal(hidden.getState().candidates.some((item) => item.text === '🤞'), false);

  const shown = new Composer(dict);
  for (const key of ['1', 'j', '4']) shown.handleKey({ key });
  shown.handleKey({ key: 'ArrowDown' });
  assert.equal(shown.getState().candidates.some((item) => item.text === '🤞'), true);

  const rareLast = new Composer(dict);
  rareLast.configure({ ...DEFAULT_SETTINGS, rareChars: false }, emptyHabits(), []);
  rareLast.handleKey({ key: 'u' });
  rareLast.handleKey({ key: 'ArrowDown' });
  const texts = rareLast.getState().candidates.map((item) => item.text);
  const rareAt = texts.findIndex((text) => [...text].some((character) => (character.codePointAt(0) ?? 0) > 0xffff));
  const commonAt = texts.findIndex((text) => text === '一');
  assert.ok(commonAt >= 0);
  if (rareAt >= 0) assert.ok(rareAt > commonAt);
});

test('candidate habit prefers the character the user chose in candidates', () => {
  const habits = emptyHabits();
  const composer = new Composer(dict);
  composer.configure({ ...DEFAULT_SETTINGS, candidateHabit: true, association: 'off' }, habits, []);
  composer.handleKey({ key: 'u' });
  composer.handleKey({ key: '3' });
  composer.handleKey({ key: 'ArrowDown' });
  const index = composer.getState().candidates.findIndex((item) => item.text === '已');
  assert.ok(index >= 0);
  composer.chooseCandidate(index);
  composer.handleKey({ key: 'Enter' });

  const again = new Composer(dict);
  again.configure({ ...DEFAULT_SETTINGS, candidateHabit: true, association: 'off' }, habits, []);
  again.handleKey({ key: 'u' });
  again.handleKey({ key: '3' });
  assert.equal(again.getState().converted, '已');
  again.handleKey({ key: 'ArrowDown' });
  assert.equal(again.getState().candidates[0]?.text, '已');
});

test('dictionary phrases beat single-character habits', () => {
  const habits = emptyHabits();
  habits.chars['ㄨㄟˋ'] = { 位: 4, 為: 1 };
  habits.chars['ㄧˊ'] = { 移: 2 };
  habits.chars['ㄌㄡˋ'] = { 漏: 1 };
  const composer = new Composer(dict);
  composer.configure(
    { ...DEFAULT_SETTINGS, candidateHabit: true, association: 'forward-then-backward' },
    habits,
    [],
  );
  type(composer, ['j', 'o', '4', 'x', 'k', '7', '1', 'u', '4', 'a', 'u', '0', '3', 'u', '.', '3', 'n', 'j', 'i', '3', 'u', '6', 'x', '.', '4']);
  assert.equal(composer.getState().composition, '為了避免有所遺漏');
  composer.handleKey({ key: 'ArrowDown' });
  assert.equal(composer.getState().candidates[0]?.text, '遺漏');

  const moreHabits = emptyHabits();
  moreHabits.chars['ㄨㄟˊ'] = { 圍: 1, 為: 1 };
  moreHabits.chars['ㄨㄟˋ'] = { 位: 4, 為: 1 };
  moreHabits.chars['ㄏㄜˊ'] = { 河: 4 };
  moreHabits.phrases['程式'] = 6;
  const slight = new Composer(dict);
  slight.configure({ ...DEFAULT_SETTINGS, candidateHabit: true }, moreHabits, []);
  type(slight, ['g', 'l', ' ', 'j', 'o', '6']);
  assert.equal(slight.getState().composition, '稍微');
  const why = new Composer(dict);
  why.configure({ ...DEFAULT_SETTINGS, candidateHabit: true }, moreHabits, []);
  type(why, ['j', 'o', '4', 'c', 'k', '6']);
  assert.equal(why.getState().composition, '為何');
  const bad = new Composer(dict);
  bad.configure({ ...DEFAULT_SETTINGS, candidateHabit: true }, moreHabits, []);
  type(bad, ['s', '8', '4', 'a', 'k', '7', 'y', 'l', ' ']);
  assert.equal(bad.getState().composition, '那麼糟');
  const soBad = new Composer(dict);
  soBad.configure({ ...DEFAULT_SETTINGS, candidateHabit: true }, moreHabits, []);
  type(soBad, ['u', '.', '3', '2', 'j', 'i', ' ', 'y', 'l', ' ']);
  assert.equal(soBad.getState().composition, '有多糟');
  const annoying = new Composer(dict);
  annoying.configure({ ...DEFAULT_SETTINGS, candidateHabit: true }, moreHabits, []);
  type(annoying, ['u', '.', '3', 'e', '.', '4', 'z', '0', '6', '2', 'k', '7']);
  assert.equal(annoying.getState().composition, '有夠煩的');
  const thisSentence = new Composer(dict);
  thisSentence.configure({ ...DEFAULT_SETTINGS, candidateHabit: true }, moreHabits, []);
  type(thisSentence, ['5', 'k', '4', 'u', ' ', 'r', 'm', '4', 'r', 'u', '.', '4', 'u', '.', '3', 'h', 'j', 'i', '4', 'j', '4']);
  assert.equal(thisSentence.getState().composition, '這一句就有錯誤');
  const actively = new Composer(dict);
  actively.configure({ ...DEFAULT_SETTINGS, candidateHabit: true }, moreHabits, []);
  type(actively, ['r', 'u', ' ', 'r', 'u', '6', '2', 'k', '7', 't', 'j', '6', 'h', 'j', 'i', '4']);
  assert.equal(actively.getState().composition, '積極地除錯');
  const attitude = new Composer(dict);
  attitude.configure({ ...DEFAULT_SETTINGS, candidateHabit: true }, moreHabits, []);
  type(attitude, ['r', 'u', ' ', 'r', 'u', '6', '2', 'k', '7', 'w', '9', '4', '2', 'j', '4']);
  assert.equal(attitude.getState().composition, '積極的態度');
  const sentenceDict = loadDictionaryFromDisk();
  sentenceDict.setPersonalFreq({ 的: 650, 是: 370, 在: 190, 再: 30, 程式: 5 });
  const restart = new Composer(sentenceDict);
  restart.configure({ ...DEFAULT_SETTINGS, candidateHabit: true, associationHabit: true, association: 'forward-then-backward' }, moreHabits, []);
  type(restart, ['f', 'u', '/', '3', 't', 'j', '/', '6', 'v', 'u', 'p', ' ', 'f', 'u', '3', '2', 'j', '/', '4', 'u', '3', 'd', '9', ' ', 'f', 'u', '3', '2', 'k', '7', 't', '/', '6', 'g', '4', 'y', '9', '4', 'r', 'u', '4', 'v', 'm', '4', 'h', 'k', '4', 'g', '4']);
  assert.equal(restart.getState().composition, '請重新啟動已開啟的程式再繼續測試');
  const calibration = new Composer(dict);
  calibration.configure({ ...DEFAULT_SETTINGS, candidateHabit: true, association: 'forward-then-backward' }, moreHabits, []);
  type(calibration, ['j', 'i', '3', 'g', '4', 'g', 'j', 'i', ' ', 's', '8', '4', 'e', 'k', '7', 'g', '4', 'r', 'u', 'l', '4', '5', '/', '4', 'm', '/', '4', '2', 'k', '7', 'r', 'm', '4', 'y', '7', 'x', '8', '7']);
  assert.equal(calibration.getState().composition, '我是說那個是校正用的句子啦');
});

test('a chosen phrase becomes the default conversion next time', () => {
  const habits = emptyHabits();
  const first = new Composer(dict);
  first.configure({ ...DEFAULT_SETTINGS, candidateHabit: true, association: 'off' }, habits, []);
  type(first, ['h', 'k', '4', 'g', '4']);
  first.handleKey({ key: 'ArrowDown' });
  const index = first.getState().candidates.findIndex((item) => item.text === '策士');
  assert.ok(index >= 0);
  first.chooseCandidate(index);
  first.handleKey({ key: 'Enter' });

  const again = new Composer(dict);
  again.configure({ ...DEFAULT_SETTINGS, candidateHabit: true, association: 'off' }, habits, []);
  type(again, ['h', 'k', '4', 'g', '4']);
  assert.equal(again.getState().converted, '策士');
});

test('candidate habit does not rewrite converted text and flip back inside a phrase', () => {
  const habits = emptyHabits();
  habits.chars['ㄊㄚ'] = { 它: 4, 他: 3 };
  const composer = new Composer(dict);
  composer.configure({
    ...DEFAULT_SETTINGS,
    candidateHabit: true,
    association: 'forward-then-backward',
    associationHabit: true,
  }, habits, []);
  type(composer, ['w', '8', 'y', '9', '4']);
  const state = composer.getState();
  assert.equal(state.converted, '他在');
  assert.equal(state.composition, '他在');
});

test('common reading wins over a polyphonic character alternate reading', () => {
  const warm = new Composer(dict);
  type(warm, ['u', '.', '4']);
  assert.equal(warm.getState().converted, '又');
  const ask = new Composer(dict);
  type(ask, ['j', 'p', '4']);
  assert.equal(ask.getState().converted, '問');
});

test('unmarked first tone prefers exact first tone over other tones', () => {
  const composer = new Composer(dict);
  type(composer, ['a', '8']);
  const committed = composer.handleKey({ key: 'Enter' });
  assert.equal(committed.commit, '嗎');
  const sentence = new Composer(dict);
  sentence.configure({ ...DEFAULT_SETTINGS, association: 'forward-then-backward' }, emptyHabits(), []);
  type(sentence, ['u', '.', '4', 'j', 'p', '4', 'a', '8', '7']);
  assert.equal(sentence.getState().converted, '又問嗎');
});

test('progressive correlative 越...越... picks 越 at both repeated readings', () => {
  for (const keys of [
    ['m', ',', '4', 'v', 'u', ';', '3', 'm', ',', '4', 'f', 'u', '4'],
    ['m', ',', '4', '2', '8', '3', 'm', ',', '4', 'g', 'j', 'p', '4'],
    ['m', ',', '4', 's', 'j', '3', 'x', 'u', '4', 'm', ',', '4', 'v', 'u', '/', '4', 'm', 'p', '4'],
  ]) {
    const composer = new Composer(dict);
    composer.configure({ ...DEFAULT_SETTINGS, association: 'forward-then-backward' }, emptyHabits(), []);
    type(composer, keys);
    assert.equal(composer.getState().converted.includes('越'), true);
    assert.equal(composer.getState().converted.startsWith('月'), false);
  }
  const angry = new Composer(dict);
  angry.configure({ ...DEFAULT_SETTINGS, association: 'forward-then-backward' }, emptyHabits(), []);
  type(angry, ['m', ',', '4', 'v', 'u', ';', '3', 'm', ',', '4', 'f', 'u', '4']);
  assert.equal(angry.getState().converted, '越想越氣');
});

test('progressive correlative 愈...愈... picks 愈 at both repeated readings', () => {
  const composer = new Composer(dict);
  composer.configure({ ...DEFAULT_SETTINGS, association: 'forward-then-backward' }, emptyHabits(), []);
  type(composer, ['m', '4', 'v', 'u', ';', '3', 'm', '4', 'f', 'u', '4']);
  assert.equal(composer.getState().converted, '愈想愈氣');
  const easy = new Composer(dict);
  easy.configure({ ...DEFAULT_SETTINGS, association: 'forward-then-backward' }, emptyHabits(), []);
  type(easy, ['m', '4', 'y', 'l', '3', 'm', '4', 'c', 'l', '3']);
  assert.equal(easy.getState().converted, '愈早愈好');
});

test('correlative pattern does not force 愈 into ordinary text', () => {
  const composer = new Composer(dict);
  composer.configure({ ...DEFAULT_SETTINGS, association: 'forward-then-backward' }, emptyHabits(), []);
  type(composer, ['r', 'u', 'l', '4', 'm', '4', 'm', '3', 'w', 'u', '3', 'm', '4']);
  assert.equal(composer.getState().converted.includes('愈'), false);
});

test('rare characters are not auto-converted when a common character exists', () => {
  const rare = '㐀';
  const local = new Dictionary({
    version: 2,
    charsExact: { 'ㄇㄚ': [rare, '嗎'] },
    charsToneless: { 'ㄇㄚ': [rare, '嗎'] },
    phrasesExact: {},
    phrasesToneless: {},
    freq: { [rare]: 1000000, 嗎: 100 },
    charExactFreq: { [`${rare}\tㄇㄚ`]: 1000000, '嗎\tㄇㄚ': 100 },
    charBaseFreq: { [`${rare}\tㄇㄚ`]: 1000000, '嗎\tㄇㄚ': 100 },
    heterophony: {},
    charFreq: { [rare]: 1000000, 嗎: 100 },
    bigram: {},
    big5Han: '嗎',
  });
  const composer = new Composer(local);
  composer.configure(DEFAULT_SETTINGS, emptyHabits(), []);
  type(composer, ['a', '8']);
  const committed = composer.handleKey({ key: 'Enter' });
  assert.equal(committed.commit, '嗎');
});

test('phrase candidates can be hidden from the candidate menu', () => {
  const shown = new Composer(dict);
  type(shown, ['s', 'u', '3', 'c', 'l', '3']);
  shown.handleKey({ key: 'ArrowDown' });
  const firstPage = shown.getState().candidates.slice(0, 10).map((item) => item.text);
  assert.equal(firstPage.includes('你好'), true);
  const phraseIndex = shown.getState().candidates.findIndex((item) => item.text === '你好');
  shown.chooseCandidate(phraseIndex);
  assert.equal(shown.getState().composition, '你好');

  const hidden = new Composer(dict);
  hidden.configure({ ...DEFAULT_SETTINGS, phraseCandidates: false }, emptyHabits(), []);
  type(hidden, ['s', 'u', '3', 'c', 'l', '3']);
  hidden.handleKey({ key: 'ArrowLeft' });
  hidden.handleKey({ key: 'ArrowLeft' });
  hidden.handleKey({ key: 'ArrowDown' });
  const texts = hidden.getState().candidates.map((item) => item.text);
  assert.equal(texts.some((text) => [...text].length > 1 && /^\p{Script=Han}+$/u.test(text)), false);
  assert.equal(texts.includes('你'), true);
});

test('personal frequency starts from the dictionary and rises after commit', () => {
  const personal = loadDictionaryFromDisk();
  const before = personal.score('你好');
  const composer = new Composer(personal);
  type(composer, ['s', 'u', '3', 'c', 'l', '3']);
  composer.handleKey({ key: 'Enter' });
  assert.equal(personal.personalCount('你'), 1);
  assert.equal(personal.personalCount('好'), 1);
  assert.equal(personal.personalCount('你好'), 1);
  assert.equal(personal.score('你好') > before, true);

  personal.setPersonalFreq({ 你好: 40 });
  assert.equal(personal.personalCount('你好'), 40);
  assert.equal(personal.score('你好') > before, true);
});

test('frequency weights can prefer a personal phrase', () => {
  const personal = loadDictionaryFromDisk();
  personal.configure({ ...DEFAULT_SETTINGS, mcbWeight: 0, mineWeight: 100 }, emptyHabits(), []);
  const before = personal.candidatesFor(['ㄘㄜˋ', 'ㄕˋ']).map((item) => item.text);
  personal.setPersonalFreq({ 策士: 5000 });
  personal.configure({ ...DEFAULT_SETTINGS, mcbWeight: 0, mineWeight: 100 }, emptyHabits(), []);
  const after = personal.candidatesFor(['ㄘㄜˋ', 'ㄕˋ']).map((item) => item.text);
  assert.equal(before[0], '測試');
  assert.equal(after[0], '策士');
});

test('forward-then-backward keeps 目的 when 一樣 follows', () => {
  const composer = new Composer(dict);
  composer.configure({ ...DEFAULT_SETTINGS, association: 'forward-then-backward' }, emptyHabits(), []);
  type(composer, ['a', 'j', '4', '2', 'u', '4']);
  assert.equal(composer.getState().converted, '目的');
  type(composer, ['u', ' ', 'u', ';', '4']);
  assert.equal(composer.getState().converted, '目的一樣');
});

test('forward-then-backward keeps 何必問 when punctuation is inserted', () => {
  const composer = new Composer(dict);
  composer.configure({ ...DEFAULT_SETTINGS, association: 'forward-then-backward' }, emptyHabits(), []);
  type(composer, ['c', 'k', '6', '1', 'u', '4', 'j', 'p', '4']);
  assert.equal(composer.getState().converted, '何必問');
  composer.handleKey({ key: ',', ctrl: true });
  assert.equal(composer.getState().composition, '何必問，');
});

test('優先 stays when 遊 follows under forward-then-backward', () => {
  const composer = new Composer(dict);
  composer.configure({ ...DEFAULT_SETTINGS, association: 'forward-then-backward' }, emptyHabits(), []);
  // ㄧㄡˉ ㄒㄧㄢˉ（空白＝陰平）再加 ㄧㄡˊ；不可被二聲「閒遊」改成「優閒遊」
  type(composer, ['u', '.', ' ', 'v', 'u', '0', ' ', 'u', '.', '6']);
  assert.equal(composer.getState().converted.slice(0, 2), '優先');
});

test('marked first tone does not match second-tone phrase 閒遊', () => {
  assert.equal(dict.candidatesFor(['ㄒㄧㄢ', 'ㄧㄡˊ'], false).some((item) => item.text === '閒遊'), false);
  assert.equal(dict.candidatesFor(['ㄧㄡ', 'ㄒㄧㄢ'], false).some((item) => item.text === '優先'), true);
  assert.equal(dict.candidatesFor(['ㄧㄡ', 'ㄒㄧㄢ'], false).some((item) => item.text === '優閒'), false);
});

test('dictionary idiom 顯而易見 is applied instead of 意見', () => {
  const composer = new Composer(dict);
  composer.configure({ ...DEFAULT_SETTINGS, association: 'forward-then-backward', associationHabit: true }, emptyHabits(), []);
  // 有 + 顯而易見 + 得常用詞
  type(composer, ['u', '.', '3', 'v', 'u', '0', '3', '-', '6', 'u', '4', 'r', 'u', '0', '4']);
  assert.equal(composer.getState().converted, '有顯而易見');
  const alone = new Composer(dict);
  alone.configure({ ...DEFAULT_SETTINGS, association: 'forward-then-backward' }, emptyHabits(), []);
  type(alone, ['v', 'u', '0', '3', '-', '6', 'u', '4', 'r', 'u', '0', '4']);
  assert.equal(alone.getState().converted, '顯而易見');
});

test('mid-frequency idioms are preferred over shorter homophones', () => {
  const composer = new Composer(dict);
  composer.configure({ ...DEFAULT_SETTINGS, association: 'forward-then-backward' }, emptyHabits(), []);
  type(composer, ['y', '4', 'b', '0', '6', '-', '6', 'b', '0', '6']);
  assert.equal(composer.getState().converted, '自然而然');
  const idiom = new Composer(dict);
  idiom.configure({ ...DEFAULT_SETTINGS, association: 'forward-then-backward' }, emptyHabits(), []);
  type(idiom, ['1', 'j', '4', 'd', 'k', '3', 'x', 'u', '3', 'm', '4']);
  assert.equal(idiom.getState().converted, '不可理喻');
});

test('shorter phrase 好意 can grow into 好意思', () => {
  const composer = new Composer(dict);
  composer.configure({ ...DEFAULT_SETTINGS, association: 'forward' }, emptyHabits(), []);
  type(composer, ['c', 'l', '3', 'u', '4']);
  assert.equal(composer.getState().converted, '好意');
  type(composer, ['n', ' ']);
  assert.equal(composer.getState().converted, '好意思');
});

test('common phrases beat first-homophone junk', () => {
  const composer = new Composer(dict);
  composer.configure({ ...DEFAULT_SETTINGS, association: 'forward-then-backward' }, emptyHabits(), []);
  type(composer, ['t', '/', '6', '2', 'j', '4']);
  assert.equal(composer.getState().converted, '程度');
  const again = new Composer(dict);
  again.configure({ ...DEFAULT_SETTINGS, association: 'forward-then-backward' }, emptyHabits(), []);
  type(again, ['t', ';', '6', 'm', '/', '4']);
  assert.equal(again.getState().converted, '常用');
  // 打包 ㄉㄚˇㄅㄠ 上架 ㄕㄤˋㄐㄧㄚˋ（包是陰平，不是ˇ）
  const pack = new Composer(dict);
  pack.configure({ ...DEFAULT_SETTINGS, association: 'forward-then-backward' }, emptyHabits(), []);
  type(pack, ['2', '8', '3', '1', 'l', ' ', 'g', ';', '4', 'r', 'u', '8', '4']);
  assert.equal(pack.getState().converted, '打包上架');
});

test('manual selection stays fixed when later context reconverts', () => {
  const composer = new Composer(dict);
  composer.configure({ ...DEFAULT_SETTINGS, association: 'backward-then-forward' }, emptyHabits(), []);
  type(composer, ['t', ';', '6', 'm', '/', '4', 'h', '6', 'm', '3']);
  const before = composer.getState().converted;
  composer.handleKey({ key: 'Home' });
  composer.handleKey({ key: 'ArrowRight' });
  composer.handleKey({ key: 'ArrowDown' });
  const target = composer.getState().targetText;
  const alt = composer.getState().candidates.find((item) => [...item.text].length === 1 && item.text !== target);
  assert.ok(alt);
  composer.chooseCandidate(composer.getState().candidates.findIndex((item) => item.text === alt.text));
  const after = composer.getState().converted;
  assert.equal(after[0], before[0]);
  assert.equal(after[1], alt.text);
  type(composer, ['2', 'k', '7']);
  assert.equal(composer.getState().converted[0], before[0]);
  assert.equal(composer.getState().converted[1], alt.text);
});

test('reading stays on the first candidate page', () => {
  const composer = new Composer(dict);
  composer.handleKey({ key: 'u' });
  composer.handleKey({ key: 'ArrowDown' });
  const state = composer.getState();
  assert.equal(state.candidates.length > 10, true);
  assert.equal(state.candidates.slice(0, 10).some((item) => item.text === 'ㄧˉ'), true);
  const index = state.candidates.findIndex((item) => item.text === 'ㄧˉ');
  composer.chooseCandidate(index);
  assert.equal(composer.getState().composition, 'ㄧˉ');
});

test('di becomes 第 before numerals', () => {
  const composer = new Composer(dict);
  composer.configure(
    { ...DEFAULT_SETTINGS, candidateHabit: true },
    { ...emptyHabits(), chars: { 'ㄉㄧˋ': { 弟: 9 } } },
    [],
  );
  type(composer, ['2', 'u', '4']);
  assert.equal(composer.getState().converted, '弟');
  composer.handleKey({ key: '1', literal: true });
  assert.equal(composer.getState().composition, '第1');
  composer.handleKey({ key: 'Home' });
  composer.handleKey({ key: 'ArrowDown' });
  assert.equal(composer.getState().candidates[0]?.text, '第');

  const chinese = new Composer(dict);
  type(chinese, ['2', 'u', '4', '-', '4']);
  assert.equal(chinese.getState().converted, '第二');

  const formal = new Composer(dict);
  type(formal, ['2', 'u', '4']);
  formal.insertPaste('壹');
  assert.equal(formal.getState().composition, '第壹');
});

test('common units follow Arabic and Chinese numerals', () => {
  const cases: Array<{ keys: string[]; expected: string }> = [
    { keys: ['e', 'k', '7'], expected: '個' },
    { keys: ['v', 'u', ';', '4'], expected: '項' },
    { keys: ['w', 'u', 'l', '6'], expected: '條' },
    { keys: ['5', 'j', '/', '3'], expected: '種' },
  ];
  for (const item of cases) {
    const composer = new Composer(dict);
    const first = composer.handleKey({ key: '3', literal: true });
    assert.equal(first.commit, '3');
    type(composer, item.keys);
    assert.equal(composer.getState().composition, item.expected);
    composer.handleKey({ key: 'ArrowDown' });
    assert.equal(composer.getState().candidates[0]?.text, item.expected);
  }

  const mixed = new Composer(dict);
  type(mixed, ['s', 'u', '3']);
  mixed.handleKey({ key: '3', literal: true });
  type(mixed, ['v', 'u', ';', '4']);
  assert.equal(mixed.getState().composition, '你3項');

  const chinese = new Composer(dict);
  type(chinese, ['n', '0', 'v', 'u', ';', '4']);
  assert.equal(chinese.getState().converted, '三項');

  const formal = new Composer(dict);
  type(formal, ['u', ' ']);
  chooseText(formal, '壹');
  type(formal, ['v', 'u', ';', '4']);
  assert.equal(formal.getState().composition, '壹項');
});

test('date and time unit combinations convert as units', () => {
  const cases: Array<{ keys: string[]; expected: string }> = [
    { keys: ['s', 'u', '0', '6', 'm', ',', '4', 'b', '4', 'g', '6', 'z', 'p', ' '], expected: '年月日時分' },
    { keys: ['s', 'u', '0', '6', 'm', ',', '4', 'b', '4', '5', '4', 'm', ',', '4', 'b', '4'], expected: '年月日至月日' },
    { keys: ['m', ',', '4', 'b', '4', '5', '4', 'm', ',', '4', 'b', '4'], expected: '月日至月日' },
    { keys: ['g', '6', 'z', 'p', 'a', 'u', 'l', '3'], expected: '時分秒' },
    { keys: ['g', '6', '-', '4', 'm', ',', '4', '5', '4', 'u', ' ', 'm', ',', '4', 'j', '3', 'b', '4'], expected: '十二月至一月五日' },
    { keys: ['g', '6', '-', '4', 'm', ',', '4', 'n', '0', 'g', '6', 'b', '4'], expected: '十二月三十日' },
    { keys: ['n', '0', ' ', 'm', ',', '4', 'u', ' ', 'b', '4'], expected: '三月一日' },
    { keys: ['n', '0', ' ', 'g', '6', 'n', '0', ' ', 'g', '6', 'z', 'p', ' '], expected: '三時三十分' },
  ];
  for (const item of cases) {
    const composer = new Composer(dict);
    type(composer, item.keys);
    assert.equal(composer.getState().composition, item.expected);
  }

  const tenMinutes = new Composer(dict);
  type(tenMinutes, ['g', '6', 'z', 'p', ' ']);
  assert.equal(tenMinutes.getState().converted, '十分');
  const diary = new Composer(dict);
  type(diary, ['b', '4', '5', '4']);
  assert.equal(diary.getState().converted, '日誌');

  const unitsFirst = new Composer(dict);
  type(unitsFirst, ['s', 'u', '0', '6', 'm', ',', '4', 'b', '4']);
  assert.equal(unitsFirst.getState().converted, '年月日');
  unitsFirst.handleKey({ key: 'Home' });
  unitsFirst.handleKey({ key: 'ArrowRight' });
  for (const character of '12') unitsFirst.handleKey({ key: character, literal: true });
  unitsFirst.handleKey({ key: 'ArrowRight' });
  for (const character of '30') unitsFirst.handleKey({ key: character, literal: true });
  assert.equal(unitsFirst.getState().composition, '年12月30日');

  const mixed = new Composer(dict);
  type(mixed, ['m', ',', '4', 'b', '4', '5', '4', 'm', ',', '4', 'b', '4']);
  assert.equal(mixed.getState().composition, '月日至月日');
  mixed.handleKey({ key: 'Home' });
  for (const character of '12') mixed.handleKey({ key: character, literal: true });
  assert.equal(mixed.getState().composition, '12月日至月日');
});

test('paste stays inside the composition', () => {
  const composer = new Composer(dict);
  type(composer, ['s', 'u', '3']);
  const state = composer.insertPaste('ABC');
  assert.equal(state.composition, '你ABC');
  assert.equal(state.commit, '');
  assert.equal(state.composing, true);
});

function chooseText(composer: Composer, text: string): void {
  composer.handleKey({ key: 'ArrowDown' });
  const index = composer.getState().candidates.findIndex((item) => item.text === text);
  assert.ok(index >= 0, `missing candidate ${text}`);
  composer.chooseCandidate(index);
}

test('up arrow opens associations for the character before the caret', () => {
  const composer = new Composer(dict);
  type(composer, ['g', '4']);
  chooseText(composer, '事');
  assert.equal(composer.getState().composition, '事');
  composer.handleKey({ key: 'ArrowUp' });
  const opened = composer.getState();
  assert.equal(opened.candidatesOpen, true);
  const texts = opened.candidates.map((item) => item.text);
  assert.equal(texts.includes('事情'), true);
  assert.equal(texts.includes('事實'), true);
  assert.equal(texts.includes('事件'), true);
  assert.equal(texts.every((text) => text.startsWith('事') && text !== '事'), true);
  const scores = opened.candidates.map((item) => item.score);
  for (let i = 1; i < scores.length; i += 1) assert.ok(scores[i - 1]! >= scores[i]!);
  const index = texts.indexOf('事實');
  composer.chooseCandidate(index);
  assert.equal(composer.getState().composition, '事實');
  assert.equal(composer.getState().candidatesOpen, false);
});

test('association menu stays closed when the setting is off', () => {
  const composer = new Composer(dict);
  composer.configure({ ...DEFAULT_SETTINGS, associationMenu: false }, emptyHabits(), []);
  type(composer, ['g', '4']);
  chooseText(composer, '事');
  composer.handleKey({ key: 'ArrowUp' });
  assert.equal(composer.getState().candidatesOpen, false);
  assert.equal(composer.getState().composition, '事');
});

test('association uses the word before the caret when it can continue', () => {
  const composer = new Composer(dict);
  type(composer, ['g', '4']);
  chooseText(composer, '事');
  composer.handleKey({ key: 'ArrowUp' });
  const fact = composer.getState().candidates.findIndex((item) => item.text === '事實');
  assert.ok(fact >= 0);
  composer.chooseCandidate(fact);
  assert.equal(composer.getState().composition, '事實');
  composer.handleKey({ key: 'ArrowUp' });
  const opened = composer.getState();
  assert.equal(opened.candidatesOpen, true);
  assert.equal(opened.candidates[0]?.text.startsWith('事實'), true);
  const next = opened.candidates.findIndex((item) => item.text === '事實上');
  assert.ok(next >= 0);
  composer.chooseCandidate(next);
  assert.equal(composer.getState().composition, '事實上');
});

test('custom phrases appear in candidates', () => {
  const composer = new Composer(dict);
  composer.configure(DEFAULT_SETTINGS, emptyHabits(), [{ text: '小花詞', reading: 'ㄒㄧㄠˇ ㄏㄨㄚ' }]);
  for (const key of ['v', 'u', 'l', '3', 'c', 'j', '8']) composer.handleKey({ key });
  composer.handleKey({ key: 'ArrowLeft' });
  composer.handleKey({ key: 'ArrowLeft' });
  composer.handleKey({ key: 'ArrowDown' });
  assert.equal(composer.getState().candidates.some((item) => item.text === '小花詞'), true);
});


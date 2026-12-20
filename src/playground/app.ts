import { Composer } from '../engine/composer.js';
import { Dictionary } from '../engine/dictionary.js';
import type { ComposerState, DictionaryData } from '../engine/types.js';

const editor = document.querySelector<HTMLTextAreaElement>('#editor')!;
const modeEl = document.querySelector('#mode')!;
const compositionEl = document.querySelector('#composition')!;
const preeditEl = document.querySelector('#preedit')!;
const candidatesEl = document.querySelector('#candidates')!;

const data = (await fetch('/dict.json').then((res) => res.json())) as DictionaryData;
const composer = new Composer(new Dictionary(data));

function render(state: ComposerState): void {
  modeEl.textContent = state.mode === 'zh' ? '中文' : '英文';
  compositionEl.textContent = state.composition || '（尚未輸入）';
  if (state.candidatesOpen && state.targetText) {
    const chars = [...state.composition];
    const target = [...state.targetText];
    preeditEl.textContent = `${chars.slice(0, state.targetOffset).join('')}【${target.join('')}】${chars.slice(state.targetOffset + target.length).join('')}`;
  } else {
    preeditEl.textContent = state.composition;
  }
  candidatesEl.replaceChildren();
  if (state.candidatesOpen) {
    state.candidates.slice(0, 9).forEach((candidate, index) => {
      const item = document.createElement('li');
      item.textContent = `${index + 1} ${candidate.text}`;
      if (index === state.candidateIndex) item.classList.add('active');
      item.addEventListener('mousedown', (event) => {
        event.preventDefault();
        composer.chooseCandidate(index);
        apply(composer.getState());
      });
      candidatesEl.append(item);
    });
  }
  if (state.commit) {
    const start = editor.selectionStart;
    const end = editor.selectionEnd;
    editor.value = `${editor.value.slice(0, start)}${state.commit}${editor.value.slice(end)}`;
    const caret = start + state.commit.length;
    editor.selectionStart = caret;
    editor.selectionEnd = caret;
  }
}

function apply(state: ComposerState): void {
  render(state);
}

function onKey(event: KeyboardEvent, up = false): void {
  if (event.metaKey || event.altKey) return;
  if (event.isComposing) return;
  const payload = {
    key: event.key,
    shift: event.shiftKey,
    ctrl: event.ctrlKey,
    alt: event.altKey,
    meta: event.metaKey,
    literal: event.code.startsWith('Numpad'),
  };
  const state = up ? composer.handleKeyUp(payload) : composer.handleKey(payload);
  const swallow =
    event.key === 'Shift' ||
    state.composing ||
    Boolean(state.commit) ||
    ['Backspace', 'Enter', 'Escape', ' ', 'ArrowDown', 'ArrowUp', 'ArrowLeft', 'ArrowRight'].includes(event.key);
  if (!up && swallow && event.key !== 'Tab') event.preventDefault();
  apply(state);
}

editor.addEventListener('keydown', (event) => onKey(event));
editor.addEventListener('keyup', (event) => onKey(event, true));
editor.focus();
render(composer.getState());

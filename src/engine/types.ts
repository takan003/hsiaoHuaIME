export type LayoutId = 'daqian' | 'eten' | 'hsu' | 'jingye';

export type InputMode = 'zh' | 'en';

export interface KeyEventLike {
  key: string;
  shift?: boolean;
  ctrl?: boolean;
  alt?: boolean;
  meta?: boolean;
  literal?: boolean;
}

export interface Candidate {
  text: string;
  reading: string;
  score: number;
  start?: number;
}

export interface SyllableState {
  reading: string;
  text: string;
  locked: boolean;
}

export interface ComposerState {
  mode: InputMode;
  layout: LayoutId;
  composing: boolean;
  preedit: string;
  converted: string;
  composition: string;
  syllables: SyllableState[];
  cursor: number;
  caret: number;
  targetIndex: number;
  targetOffset: number;
  targetText: string;
  candidates: Candidate[];
  candidateIndex: number;
  candidatesOpen: boolean;
  associationOpen: boolean;
  commit: string;
  fullWidth: boolean;
}

export interface DictionaryData {
  version: number;
  charsExact: Record<string, string[]>;
  charsToneless: Record<string, string[]>;
  phrasesExact: Record<string, string[]>;
  phrasesToneless: Record<string, string[]>;
  freq: Record<string, number>;
  charExactFreq?: Record<string, number>;
  charBaseFreq?: Record<string, number>;
  heterophony: Record<string, string>;
  charFreq: Record<string, number>;
  bigram: Record<string, number>;
  big5Han?: string;
}

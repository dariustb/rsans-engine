// Finds lines of lyrics too wide for the video, which it cuts off at the edge.
// Lines are laid out as the engine lays them out (Ass::LineInfo and
// Ass::lineLeftX in engine/src/core/rsans_ass.cpp).

import type { LyricAlign, Token } from "./project";

// Where a left-aligned line starts, in video pixels, as in the engine
export const LEFT_MARGIN = 50;

export interface LyricLine {
  number: number; // From 1, as shown to the user
  firstWord: number; // Index of its first word in the project's tokens
  text: string;
}

// The lines as the engine reads them: runs of words with the same lineIndex,
// in order, joined by spaces, with a comma kept next to the word before it
export function lyricLines(tokens: Token[]): LyricLine[] {
  const lines: LyricLine[] = [];
  tokens.forEach((token, i) => {
    const current = lines[lines.length - 1];
    if (i === 0 || token.lineIndex !== tokens[i - 1].lineIndex) {
      lines.push({ number: lines.length + 1, firstWord: i, text: token.text });
    } else {
      current.text += token.text === "," ? token.text : ` ${token.text}`;
    }
  });
  return lines;
}

// How wide a line can be before the video cuts it off
export function roomForLine(videoWidth: number, align: LyricAlign | undefined): number {
  return align === "center" ? videoWidth : videoWidth - LEFT_MARGIN;
}

export interface WideLine extends LyricLine {
  overBy: number; // Video pixels past the edge, rounded up
}

// The lines wider than there's room for, measured by `measure` in video pixels
export function wideLines(lines: LyricLine[], measure: (text: string) => number, room: number): WideLine[] {
  return lines.flatMap((line) => {
    const overBy = Math.ceil(measure(line.text) - room);
    return overBy > 0 ? [{ ...line, overBy }] : [];
  });
}

// Measures text in a CSS font family at a size in video pixels, as the preview draws it
export function canvasMeasure(family: string, size: number): (text: string) => number {
  const context = document.createElement("canvas").getContext("2d");
  if (!context) {
    return () => 0;
  }
  context.font = `normal ${size}px ${family}`;
  return (text) => context.measureText(text).width;
}

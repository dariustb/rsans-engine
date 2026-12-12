import { describe, expect, it } from "vitest";
import { lyricLines, roomForLine, wideLines } from "./line-fit";
import type { Token } from "./project";

function word(text: string, lineIndex: number): Token {
  return { id: 0, text, startMs: 0, endMs: 0, lineIndex, rhymeIndex: null };
}

// Ten video pixels a character
const measure = (text: string) => text.length * 10;

describe("lyricLines", () => {
  it("joins each line's words as the engine does, with commas next to the word before", () => {
    const lines = lyricLines([word("Hello", 0), word(",", 0), word("world", 0), word("again", 3)]);
    expect(lines).toEqual([
      { number: 1, firstWord: 0, text: "Hello, world" },
      { number: 2, firstWord: 3, text: "again" },
    ]);
  });

  it("starts a new line whenever the line number changes, as runs in order", () => {
    const lines = lyricLines([word("a", 0), word("b", 1), word("c", 0)]);
    expect(lines.map((line) => line.text)).toEqual(["a", "b", "c"]);
  });

  it("has no lines without words", () => {
    expect(lyricLines([])).toEqual([]);
  });
});

describe("roomForLine", () => {
  it("leaves out the left margin for left-aligned lines", () => {
    expect(roomForLine(1080, undefined)).toBe(1030);
    expect(roomForLine(1080, "left")).toBe(1030);
  });

  it("gives centered lines the whole width", () => {
    expect(roomForLine(1080, "center")).toBe(1080);
  });
});

describe("wideLines", () => {
  const lines = lyricLines([word("short", 0), word("a much longer line", 1), word("exactly", 2)]);

  it("finds the lines past the edge, and by how much", () => {
    // 60 is room for "short" (50), but not "exactly" (70) or the long one (180)
    expect(wideLines(lines, measure, 60)).toEqual([
      { number: 2, firstWord: 1, text: "a much longer line", overBy: 120 },
      { number: 3, firstWord: 2, text: "exactly", overBy: 10 },
    ]);
  });

  it("lets a line exactly fill the room", () => {
    expect(wideLines(lines, measure, 180)).toEqual([]);
  });
});

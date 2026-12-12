import { beforeEach, describe, expect, it } from "vitest";
import { defaultProject, type Token } from "./project";
import { ws, type RunState } from "./workspace.svelte";

function word(id: number, text: string, startMs: number, endMs: number, lineIndex = 0, rhymeIndex: number | null = null): Token {
  return { id, text, startMs, endMs, lineIndex, rhymeIndex };
}

// Opens a project of these words; the song's length in seconds, if known
function open(tokens: Token[], length: number | null = null) {
  ws.project = { ...defaultProject(), audio: { path: "", length }, tokens };
  ws.selectedWord = 0;
  ws.rhymesOutOfDate = false;
  ws.exported = false;
  ws.run = null;
  ws.confirm = null;
}

function startRunning() {
  ws.run = { status: "running", step: "analyze" } as RunState;
}

// Each word's [start, end]
function timings(): [number, number][] {
  return ws.tokens.map((t) => [t.startMs, t.endMs]);
}

function texts(): string[] {
  return ws.tokens.map((t) => t.text);
}

function lines(): number[] {
  return ws.tokens.map((t) => t.lineIndex);
}

// Four half-second words, the first two on line 0 and the rest on line 1
function fourWords(): Token[] {
  return [word(1, "a", 0, 500, 0), word(2, "b", 500, 1000, 0), word(3, "c", 1000, 1500, 1), word(4, "d", 1500, 2000, 1)];
}

beforeEach(() => open([]));

describe("selecting and changing words", () => {
  it("keeps the selection on a word", () => {
    open(fourWords());
    ws.selectWord(10);
    expect(ws.selectedWord).toBe(3);
    ws.selectWord(-1);
    expect(ws.selectedWord).toBe(0);
  });

  it("marks rhymes out of date when a rhymed project's words change", () => {
    open([word(1, "cat", 0, 500, 0, 0), word(2, "hat", 500, 1000, 0, 0)]);
    ws.exported = true;
    ws.setWordText(1, "bat");
    expect(texts()).toEqual(["cat", "bat"]);
    expect(ws.rhymesOutOfDate).toBe(true);
    expect(ws.exported).toBe(false);
  });

  it("changes nothing when the text is the same", () => {
    open([word(1, "cat", 0, 500, 0, 0)]);
    ws.setWordText(0, "cat");
    expect(ws.rhymesOutOfDate).toBe(false);
  });

  it("sets a word's rhyme group by hand", () => {
    open(fourWords());
    ws.setWordRhyme(2, 4);
    expect(ws.tokens[2].rhymeIndex).toBe(4);
    expect(ws.newRhymeGroup()).toBe(5);
  });

  it("leaves the words alone while a step runs", () => {
    open(fourWords());
    startRunning();
    ws.setWordText(0, "z");
    ws.deleteWord(0);
    ws.nudgeWord(0, "move", 100);
    expect(ws.addWord(true)).toBeNull();
    expect(texts()).toEqual(["a", "b", "c", "d"]);
    expect(timings()[0]).toEqual([0, 500]);
  });
});

describe("deleteWord", () => {
  it("removes the word and selects the one that took its place", () => {
    open(fourWords());
    ws.deleteWord(1);
    expect(texts()).toEqual(["a", "c", "d"]);
    expect(ws.selectedWord).toBe(1);
  });

  it("selects the new last word after deleting the last", () => {
    open(fourWords());
    ws.deleteWord(3);
    expect(ws.selectedWord).toBe(2);
  });
});

describe("addWord", () => {
  it("fills the gap after the selected word, on its line", () => {
    open([word(1, "a", 0, 500), word(7, "b", 900, 1400)]);
    expect(ws.addWord(true)).toBe(1);
    expect(ws.tokens[1]).toEqual({ id: 8, text: "word", startMs: 500, endMs: 900, lineIndex: 0, rhymeIndex: null });
    expect(ws.selectedWord).toBe(1);
  });

  it("fills at most a second of a long gap, next to the selected word", () => {
    open([word(1, "a", 0, 500), word(2, "b", 3000, 3500)]);
    ws.addWord(true);
    expect(timings()[1]).toEqual([500, 1500]);
  });

  it("takes the second half of the word before when there's no gap", () => {
    open(fourWords());
    ws.addWord(true);
    expect(timings().slice(0, 3)).toEqual([
      [0, 250],
      [250, 500],
      [500, 1000],
    ]);
  });

  it("added before the first word of a line, sits next to the line's words", () => {
    // Selecting "c", the first word of line 1, with a gap before it
    open([word(1, "a", 0, 500, 0), word(2, "b", 500, 1000, 0), word(3, "c", 3000, 3500, 1)]);
    ws.selectWord(2);
    ws.addWord(false);
    expect(ws.tokens[2].lineIndex).toBe(1);
    expect(timings()[2]).toEqual([2000, 3000]);
  });

  it("takes the first half of the word after at the start of a line with no gap", () => {
    open(fourWords());
    ws.selectWord(2);
    ws.addWord(false);
    expect(ws.tokens[2].lineIndex).toBe(1);
    expect(timings().slice(1, 4)).toEqual([
      [500, 1000],
      [1000, 1250],
      [1250, 1500],
    ]);
  });

  it("marks rhymes out of date", () => {
    open([word(1, "cat", 0, 500, 0, 0)]);
    ws.addWord(true);
    expect(ws.rhymesOutOfDate).toBe(true);
  });
});

describe("nudgeWord", () => {
  it("moving a start earlier takes over the end of the word before", () => {
    open(fourWords());
    ws.nudgeWord(1, "start", -200);
    expect(timings().slice(0, 2)).toEqual([
      [0, 300],
      [300, 1000],
    ]);
  });

  it("leaves the word before at least 10ms long", () => {
    open(fourWords());
    ws.nudgeWord(1, "start", -1000);
    expect(timings().slice(0, 2)).toEqual([
      [0, 10],
      [10, 1000],
    ]);
  });

  it("never moves a start past its own end", () => {
    open(fourWords());
    ws.nudgeWord(1, "start", 2000);
    expect(timings()[1]).toEqual([1000, 1000]);
  });

  it("pushing an end later moves the next word's start", () => {
    open(fourWords());
    ws.nudgeWord(1, "end", 200);
    expect(timings().slice(1, 3)).toEqual([
      [500, 1200],
      [1200, 1500],
    ]);
    expect(ws.tokens[1].endSet).toBeUndefined();
  });

  it("pulling an end earlier leaves a gap, set by hand", () => {
    open(fourWords());
    ws.nudgeWord(1, "end", -200);
    expect(timings().slice(1, 3)).toEqual([
      [500, 800],
      [1000, 1500],
    ]);
    expect(ws.tokens[1].endSet).toBe(true);
  });

  it("a gap set by hand survives the word after it being moved", () => {
    open(fourWords());
    ws.nudgeWord(1, "end", -200);
    ws.nudgeWord(2, "start", 100);
    expect(timings().slice(1, 3)).toEqual([
      [500, 800],
      [1100, 1500],
    ]);
  });

  it("running into a gap set by hand closes it", () => {
    open(fourWords());
    ws.nudgeWord(1, "end", -200);
    ws.nudgeWord(2, "start", -300);
    expect(timings().slice(1, 3)).toEqual([
      [500, 700],
      [700, 1500],
    ]);
    expect(ws.tokens[1].endSet).toBeUndefined();
  });

  it("moving a word drags the edges of both neighbours", () => {
    open(fourWords());
    ws.nudgeWord(1, "move", 100);
    expect(timings().slice(0, 3)).toEqual([
      [0, 600],
      [600, 1100],
      [1100, 1500],
    ]);
  });

  it("never moves the last word past the end of the song", () => {
    open(fourWords(), 2.1);
    ws.nudgeWord(3, "move", 500);
    expect(timings()[3]).toEqual([1600, 2100]);
  });
});

describe("anchorWordStart", () => {
  it("shifts the word and those after it, with no anchors", () => {
    open(fourWords());
    ws.anchorWordStart(1, 700);
    expect(timings()).toEqual([
      [0, 500],
      [700, 1200],
      [1200, 1700],
      [1700, 2200],
    ]);
    expect(ws.tokens[1].anchored).toBe(true);
  });

  it("spreads the words after it evenly to the end of the song, rather than piling them up there", () => {
    open(fourWords(), 2);
    ws.anchorWordStart(1, 1700);
    expect(timings()).toEqual([
      [0, 500],
      [1700, 1800],
      [1800, 1900],
      [1900, 2000],
    ]);
  });

  it("spreads words already piled up at the end once a later start is set", () => {
    open([word(1, "a", 0, 500), word(2, "b", 2000, 2000), word(3, "c", 2000, 2000), word(4, "d", 2000, 2000)], 2);
    ws.anchorWordStart(1, 1400);
    expect(timings()).toEqual([
      [0, 500],
      [1400, 1600],
      [1600, 1800],
      [1800, 2000],
    ]);
  });

  it("still just shifts the words after it when they fit in the song", () => {
    open(fourWords(), 3);
    ws.anchorWordStart(1, 700);
    expect(timings()[3]).toEqual([1700, 2200]);
  });

  it("pushes back the words before it where they'd overlap", () => {
    open(fourWords());
    ws.anchorWordStart(2, 600);
    expect(timings()).toEqual([
      [0, 100],
      [100, 600],
      [600, 1100],
      [1100, 1600],
    ]);
  });

  it("stretches the words between it and the anchor before it", () => {
    open(fourWords());
    ws.anchorWordStart(0, 0);
    ws.anchorWordStart(3, 2000);
    expect(timings()).toEqual([
      [0, 667],
      [667, 1333],
      [1333, 2000],
      [2000, 2500],
    ]);
  });

  it("fits the words between two anchors", () => {
    open(fourWords());
    ws.anchorWordStart(0, 0);
    ws.anchorWordStart(3, 1500);
    ws.anchorWordStart(1, 1000);
    expect(timings()).toEqual([
      [0, 1000],
      [1000, 1250],
      [1250, 1500],
      [1500, 2000],
    ]);
  });

  it("spreads words evenly when they were out of order", () => {
    open([word(1, "a", 0, 500), word(2, "b", 1200, 1300), word(3, "c", 400, 600), word(4, "d", 1500, 2000)]);
    ws.anchorWordStart(0, 0);
    ws.anchorWordStart(3, 1500);
    expect(timings().slice(0, 3)).toEqual([
      [0, 500],
      [500, 1000],
      [1000, 1500],
    ]);
  });

  it("refuses a start before the anchor behind it", () => {
    open(fourWords());
    ws.anchorWordStart(1, 500);
    ws.anchorWordStart(2, 400);
    expect(ws.notice).toContain('before "b"');
    expect(ws.tokens[2].anchored).toBeUndefined();
    expect(timings()[2]).toEqual([1000, 1500]);
  });

  it("refuses a start after the anchor ahead of it", () => {
    open(fourWords());
    ws.anchorWordStart(2, 1000);
    ws.anchorWordStart(1, 1200);
    expect(ws.notice).toContain('after "c"');
    expect(timings()[1]).toEqual([500, 1000]);
  });

  it("lets a word move again once its anchor is cleared", () => {
    open(fourWords());
    ws.anchorWordStart(1, 500);
    ws.clearAnchor(1);
    ws.anchorWordStart(2, 400);
    expect(ws.tokens[1].anchored).toBeUndefined();
    expect(ws.tokens[2].startMs).toBe(400);
  });
});

describe("resetTimings", () => {
  it("asks first, then spreads the words evenly across the song", () => {
    open(fourWords().map((t) => ({ ...t, anchored: true, endSet: true })), 8);
    ws.resetTimings();
    expect(timings()[0]).toEqual([0, 500]);
    ws.acceptConfirm();
    expect(timings()).toEqual([
      [0, 2000],
      [2000, 4000],
      [4000, 6000],
      [6000, 8000],
    ]);
    expect(ws.tokens.some((t) => t.anchored || t.endSet)).toBe(false);
  });

  it("gives each word half a second when the song's length isn't known", () => {
    open([word(1, "a", 0, 0), word(2, "b", 0, 0)]);
    ws.resetTimings();
    ws.acceptConfirm();
    expect(timings()).toEqual([
      [0, 500],
      [500, 1000],
    ]);
  });

  it("changes nothing if cancelled", () => {
    open(fourWords(), 8);
    ws.resetTimings();
    ws.cancelConfirm();
    expect(timings()[3]).toEqual([1500, 2000]);
  });
});

describe("clearRhymes", () => {
  it("asks first, then takes every word out of its group", () => {
    open([word(1, "cat", 0, 500, 0, 0), word(2, "hat", 500, 1000, 0, 1)]);
    ws.rhymesOutOfDate = true;
    ws.clearRhymes();
    expect(ws.confirm?.body).toContain("all 2 groups");
    ws.acceptConfirm();
    expect(ws.hasRhymes).toBe(false);
    expect(ws.rhymesOutOfDate).toBe(false);
  });
});

describe("moveWordLine", () => {
  // Lines: [a b] [c d]
  it("up: the word and those before it on its line join the line above", () => {
    open(fourWords());
    ws.moveWordLine(2, "up");
    expect(lines()).toEqual([0, 0, 0, 1]);
  });

  it("down: the word and those after it on its line join the line below", () => {
    open(fourWords());
    ws.moveWordLine(0, "down");
    expect(lines()).toEqual([0, 0, 0, 0]);
  });

  it("down from the middle of a line splits it", () => {
    open([...fourWords().slice(0, 2), word(5, "e", 750, 1000, 0), ...fourWords().slice(2)].sort((x, y) => x.startMs - y.startMs));
    // Lines: [a b e] [c d]; moving b down takes e with it
    ws.moveWordLine(1, "down");
    expect(texts()).toEqual(["a", "b", "e", "c", "d"]);
    expect(lines()).toEqual([0, 1, 1, 1, 1]);
  });

  it("new above and new below break the line at the word", () => {
    open(fourWords());
    ws.moveWordLine(0, "new-above");
    expect(lines()).toEqual([0, 1, 2, 2]);
    open(fourWords());
    ws.moveWordLine(3, "new-below");
    expect(lines()).toEqual([0, 0, 1, 2]);
  });

  it("numbers the lines from 0 in order, closing gaps", () => {
    open([word(1, "a", 0, 500, 2), word(2, "b", 500, 1000, 7), word(3, "c", 1000, 1500, 7)]);
    ws.moveWordLine(2, "new-below");
    expect(lines()).toEqual([0, 1, 2]);
  });

  it("says which moves would change anything, and how many words go along", () => {
    open(fourWords());
    expect(ws.canMoveWordLine(0, "up")).toBe(false);
    expect(ws.canMoveWordLine(3, "down")).toBe(false);
    expect(ws.canMoveWordLine(0, "new-below")).toBe(false);
    expect(ws.canMoveWordLine(1, "new-above")).toBe(false);
    expect(ws.canMoveWordLine(2, "up")).toBe(true);
    expect(ws.wordsMovedWith(3, "up")).toBe(1);
    expect(ws.wordsMovedWith(2, "down")).toBe(1);
  });

  it("does nothing for a move that wouldn't change anything", () => {
    open(fourWords());
    ws.moveWordLine(0, "up");
    expect(lines()).toEqual([0, 0, 1, 1]);
  });
});

describe("undo and redo", () => {
  it("has nothing to undo in a newly opened project", () => {
    open(fourWords());
    expect(ws.undoLabel).toBeNull();
    expect(ws.redoLabel).toBeNull();
  });

  it("undoes and redoes an edit, with the selection it had", () => {
    open(fourWords());
    ws.selectWord(1);
    ws.deleteWord(1);
    expect(texts()).toEqual(["a", "c", "d"]);
    expect(ws.undoLabel).toBe("delete word");

    ws.selectWord(2);
    ws.undo();
    expect(texts()).toEqual(["a", "b", "c", "d"]);
    expect(ws.selectedWord).toBe(1);
    expect(ws.redoLabel).toBe("delete word");

    ws.redo();
    expect(texts()).toEqual(["a", "c", "d"]);
    expect(ws.undoLabel).toBe("delete word");
    expect(ws.redoLabel).toBeNull();
  });

  it("undoes edits in turn, newest first", () => {
    open(fourWords());
    ws.addWord(true);
    ws.moveWordLine(3, "up");
    ws.anchorWordStart(0, 100);
    ws.undo();
    expect(ws.undoLabel).toBe("move word to another line");
    ws.undo();
    ws.undo();
    expect(texts()).toEqual(["a", "b", "c", "d"]);
    expect(lines()).toEqual([0, 0, 1, 1]);
    expect(timings()[0]).toEqual([0, 500]);
    expect(ws.undoLabel).toBeNull();
  });

  it("undoes typing into a word in one step", () => {
    open(fourWords());
    ws.setWordText(0, "h");
    ws.setWordText(0, "he");
    ws.setWordText(0, "hey");
    ws.undo();
    expect(texts()[0]).toBe("a");
    expect(ws.undoLabel).toBeNull();
  });

  it("undoes repeated nudges of the same edge in one step, and others separately", () => {
    open(fourWords());
    ws.nudgeWord(1, "start", -50);
    ws.nudgeWord(1, "start", -50);
    ws.nudgeWord(1, "end", 50);
    ws.undo();
    expect(timings()[1]).toEqual([400, 1000]);
    ws.undo();
    expect(timings()[1]).toEqual([500, 1000]);
  });

  it("forgets what could be redone once something new is edited", () => {
    open(fourWords());
    ws.deleteWord(0);
    ws.undo();
    ws.setWordRhyme(0, 2);
    expect(ws.redoLabel).toBeNull();
    expect(ws.undoLabel).toBe("change rhyme group");
  });

  it("brings back rhyme groups and the out-of-date mark", () => {
    open([word(1, "cat", 0, 500, 0, 0), word(2, "hat", 500, 1000, 0, 0)]);
    ws.setWordText(1, "bat");
    expect(ws.rhymesOutOfDate).toBe(true);
    ws.clearRhymes();
    ws.acceptConfirm();
    ws.undo();
    expect(ws.hasRhymes).toBe(true);
    ws.undo();
    expect(texts()).toEqual(["cat", "hat"]);
    expect(ws.rhymesOutOfDate).toBe(false);
  });

  it("undoes confirmed resets, but not cancelled ones", () => {
    open(fourWords(), 8);
    ws.resetTimings();
    ws.cancelConfirm();
    expect(ws.undoLabel).toBeNull();
    ws.resetTimings();
    ws.acceptConfirm();
    ws.undo();
    expect(timings()[3]).toEqual([1500, 2000]);
  });

  it("leaves the words alone while a step runs", () => {
    open(fourWords());
    ws.deleteWord(0);
    startRunning();
    expect(ws.undoLabel).toBeNull();
    ws.undo();
    expect(texts()).toEqual(["b", "c", "d"]);
  });

  it("starts afresh for another project", () => {
    open(fourWords());
    ws.deleteWord(0);
    open(fourWords());
    expect(ws.undoLabel).toBeNull();
    ws.undo();
    expect(texts()).toEqual(["a", "b", "c", "d"]);
  });

  it("doesn't count edits that change nothing", () => {
    open(fourWords());
    ws.setWordText(0, "a");
    ws.setWordRhyme(0, null);
    ws.clearAnchor(0);
    expect(ws.undoLabel).toBeNull();
  });
});

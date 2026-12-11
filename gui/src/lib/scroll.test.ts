import { describe, expect, it } from "vitest";
import { planScroll, scrollOffsetAt, type ScrollPlan } from "./scroll";

// The same layout as the engine's scroll tests (tests/rsans_ass.t.cpp): the
// lyrics start at 1155 on a 1920-tall video with 60 between lines, so 11 fit
// above the bottom margin and the sung line is kept on row 3
const TOP = 1155;
const HEIGHT = 1920;
const LINE_HEIGHT = 60;

// A line every half second
function lineStarts(count: number): number[] {
  return Array.from({ length: count }, (_, i) => i * 500);
}

function plan(starts: number[]): ScrollPlan {
  return planScroll(starts, TOP, HEIGHT, LINE_HEIGHT);
}

describe("planScroll", () => {
  it("doesn't scroll lines that fit", () => {
    expect(plan(lineStarts(11))).toEqual({ visibleLines: 11, overflows: false, steps: [{ startMs: 0, offset: 0 }] });
  });

  it("keeps the sung line a third of the way down until the last line reaches the bottom", () => {
    // As the engine: the fifth line (2s) starts the scrolling, and the 13th (6s)
    // brings the last of twenty lines to the bottom
    const result = plan(lineStarts(20));
    expect(result.visibleLines).toBe(11);
    expect(result.overflows).toBe(true);
    expect(result.steps).toEqual([
      { startMs: 0, offset: 0 },
      { startMs: 2000, offset: 1 },
      { startMs: 2500, offset: 2 },
      { startMs: 3000, offset: 3 },
      { startMs: 3500, offset: 4 },
      { startMs: 4000, offset: 5 },
      { startMs: 4500, offset: 6 },
      { startMs: 5000, offset: 7 },
      { startMs: 5500, offset: 8 },
      { startMs: 6000, offset: 9 },
    ]);
  });

  it("scrolls lines that start together as one step", () => {
    const starts = lineStarts(20);
    starts[5] = 2000;
    const { steps } = plan(starts);
    expect(steps.slice(0, 3)).toEqual([
      { startMs: 0, offset: 0 },
      { startMs: 2000, offset: 2 },
      { startMs: 3000, offset: 3 },
    ]);
  });

  it("never steps back in time for a line that starts before the one above it", () => {
    const starts = lineStarts(20);
    starts[5] = 1000; // Out of order, as badly synced words can be
    const { steps } = plan(starts);
    expect(steps[1]).toEqual({ startMs: 2000, offset: 2 });
    for (let i = 1; i < steps.length; i++) {
      expect(steps[i].startMs).toBeGreaterThan(steps[i - 1].startMs);
    }
  });

  it("opens on the first lines and doesn't scroll untimed lyrics", () => {
    const result = plan(new Array(20).fill(0));
    expect(result.overflows).toBe(true);
    expect(result.steps).toEqual([{ startMs: 0, offset: 0 }]);
  });

  it("shows at least one line however little room there is", () => {
    expect(planScroll(lineStarts(3), 1900, HEIGHT, LINE_HEIGHT).visibleLines).toBe(1);
  });
});

describe("scrollOffsetAt", () => {
  const twenty = plan(lineStarts(20));

  it("is the opening view before the first step", () => {
    expect(scrollOffsetAt(twenty, 0)).toBe(0);
    expect(scrollOffsetAt(twenty, 1999)).toBe(0);
  });

  it("slides up a line over 300ms", () => {
    expect(scrollOffsetAt(twenty, 2000)).toBe(0);
    expect(scrollOffsetAt(twenty, 2150)).toBeCloseTo(0.5);
    expect(scrollOffsetAt(twenty, 2300)).toBe(1);
    expect(scrollOffsetAt(twenty, 2499)).toBe(1);
  });

  it("stays at the last step's offset to the end", () => {
    expect(scrollOffsetAt(twenty, 6300)).toBe(9);
    expect(scrollOffsetAt(twenty, 60_000)).toBe(9);
  });

  it("finishes a slide before the next step when the steps are close", () => {
    const close: ScrollPlan = {
      visibleLines: 11,
      overflows: true,
      steps: [
        { startMs: 0, offset: 0 },
        { startMs: 1000, offset: 1 },
        { startMs: 1100, offset: 2 },
      ],
    };
    expect(scrollOffsetAt(close, 1050)).toBeCloseTo(0.5);
    expect(scrollOffsetAt(close, 1100)).toBe(1);
  });

  it("doesn't move a plan that doesn't scroll", () => {
    expect(scrollOffsetAt(plan(lineStarts(2)), 5000)).toBe(0);
  });
});

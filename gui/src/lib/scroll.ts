// How the lyrics scroll when there are more lines than fit below the header.
// The same plan as the engine's (Ass::planScroll in rsans_ass.cpp), so the
// preview moves the lines as the video does.

export const LYRICS_BOTTOM_MARGIN = 75; // Below the lowest line that scrolling shows
export const SCROLL_MS = 300; // How long the lyrics take to slide up a line

// From startMs, the lyrics are moved up by offset lines
export type ScrollStep = { startMs: number; offset: number };

export type ScrollPlan = {
  visibleLines: number;
  overflows: boolean; // More lines than fit: they're cut off at the bottom margin
  steps: ScrollStep[]; // Only one, at 0 with offset 0, when nothing scrolls
};

// The line being sung is kept about a third of the way down, until the last
// line reaches the bottom. lineStarts is when each line's first word starts.
export function planScroll(lineStarts: number[], top: number, videoHeight: number, lineHeight: number): ScrollPlan {
  const steps: ScrollStep[] = [{ startMs: 0, offset: 0 }];
  const visibleLines = Math.max(1, Math.floor((videoHeight - LYRICS_BOTTOM_MARGIN - top) / lineHeight));
  const total = lineStarts.length;
  const overflows = total > visibleLines;
  if (!overflows) {
    return { visibleLines, overflows, steps };
  }
  const focusRow = Math.floor(visibleLines / 3);
  const maxOffset = total - visibleLines;
  for (let line = 1; line < total; line++) {
    const offset = Math.min(maxOffset, Math.max(0, line - focusRow));
    const last = steps[steps.length - 1];
    if (offset === last.offset) {
      continue;
    }
    const startMs = Math.max(lineStarts[line], last.startMs);
    if (startMs === 0) {
      continue; // Lines not timed yet, or sung from the very start, don't scroll the opening view
    }
    if (startMs === last.startMs && steps.length > 1) {
      last.offset = offset; // Lines starting together scroll as one step
    } else {
      steps.push({ startMs, offset });
    }
  }
  return { visibleLines, overflows, steps };
}

// How many lines the lyrics are moved up at a moment, part way through a slide
export function scrollOffsetAt(plan: ScrollPlan, ms: number): number {
  const { steps } = plan;
  let i = 0;
  while (i + 1 < steps.length && steps[i + 1].startMs <= ms) {
    i++;
  }
  if (i === 0) {
    return steps[0].offset;
  }
  const step = steps[i];
  const previous = steps[i - 1].offset;
  const stepEnd = i + 1 < steps.length ? steps[i + 1].startMs : Infinity;
  const slide = Math.min(SCROLL_MS, stepEnd - step.startMs);
  const progress = slide > 0 ? Math.min(1, (ms - step.startMs) / slide) : 1;
  return previous + (step.offset - previous) * progress;
}

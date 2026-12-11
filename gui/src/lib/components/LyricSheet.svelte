<script lang="ts">
  import { ws } from "#lib/workspace.svelte.ts";
  import { formatTime, groupColor, isComma, textOn, type Token } from "#lib/project.ts";
  import type { Snippet } from "svelte";

  // "lyrics" shows each word's rhyme color as an underline, for reading;
  // "rhymes" fills words with their color, as in the video
  // toolbar: controls kept at the top, under the keyboard hint; before: anything
  // between them and the lyrics, which scrolls away
  let {
    mode,
    onedit,
    toolbar,
    before,
  }: { mode: "lyrics" | "rhymes"; onedit: () => void; toolbar?: Snippet; before?: Snippet } = $props();

  let sheet: HTMLDivElement;
  let barHeight = $state(0); // So a word scrolled to isn't left under the bar

  const lines = $derived.by(() => {
    const byLine = new Map<number, { token: Token; index: number }[]>();
    ws.tokens.forEach((token, index) => {
      byLine.set(token.lineIndex, [...(byLine.get(token.lineIndex) ?? []), { token, index }]);
    });
    return [...byLine.entries()].sort((a, b) => a[0] - b[0]).map(([line, words]) => ({ line, words }));
  });

  function moveTo(index: number) {
    ws.selectWord(index);
    requestAnimationFrame(() => {
      const element = sheet?.querySelector<HTMLElement>(`[data-word="${ws.selectedWord}"]`);
      element?.focus();
      element?.scrollIntoView({ block: "nearest" });
    });
  }

  function moveLine(direction: -1 | 1) {
    const lineAt = lines.findIndex((l) => l.words.some((w) => w.index === ws.selectedWord));
    const target = lines[lineAt + direction];
    if (target) {
      const column = lines[lineAt].words.findIndex((w) => w.index === ws.selectedWord);
      moveTo(target.words[Math.min(column, target.words.length - 1)].index);
    }
  }

  // [ and ] nudge the word's start earlier or later; with Shift, its end. Alt
  // makes the step finer. Matched by key position, since Shift and Alt change
  // the character typed ({, or “ on a Mac).
  const NUDGE_MS = 50;
  const FINE_NUDGE_MS = 10;

  function onKeydown(event: KeyboardEvent) {
    if ((event.code === "BracketLeft" || event.code === "BracketRight") && !event.ctrlKey && !event.metaKey) {
      const step = event.altKey ? FINE_NUDGE_MS : NUDGE_MS;
      ws.nudgeWord(ws.selectedWord, event.shiftKey ? "end" : "start", event.code === "BracketLeft" ? -step : step);
      event.preventDefault();
      return;
    }
    // Alt+Up/Down moves the word to the line above or below; with Shift, onto a new line
    if (event.altKey && !event.ctrlKey && !event.metaKey && (event.key === "ArrowUp" || event.key === "ArrowDown")) {
      const up = event.key === "ArrowUp";
      ws.moveWordLine(ws.selectedWord, event.shiftKey ? (up ? "new-above" : "new-below") : up ? "up" : "down");
      moveTo(ws.selectedWord);
      event.preventDefault();
      return;
    }
    if (event.ctrlKey || event.metaKey || event.altKey) {
      return;
    }
    switch (event.key) {
      case "ArrowLeft":
        moveTo(ws.selectedWord - 1);
        break;
      case "ArrowRight":
        moveTo(ws.selectedWord + 1);
        break;
      case "ArrowUp":
        moveLine(-1);
        break;
      case "ArrowDown":
        moveLine(1);
        break;
      case "Enter":
        onedit();
        break;
      case " ":
        ws.playFromWordOrPause();
        break;
      case "a":
      case "b":
        if (ws.addWord(event.key === "a") !== null) {
          onedit();
        }
        break;
      case "Delete":
        ws.deleteWord(ws.selectedWord);
        moveTo(ws.selectedWord);
        break;
      default:
        return;
    }
    event.preventDefault();
  }
</script>

<!-- Fills the step's area: the toolbar and hint stay at the top as the lyrics
     scroll, and the lyrics are centered below them while every line fits -->
<div class="flex flex-1 flex-col">
  <!-- The grain is pinned to the window, so this background lines up with the area's own -->
  <div bind:clientHeight={barHeight} class="sticky top-0 z-10 flex flex-col gap-3 bg-grain pt-3 pb-2">
    <p class="select-none text-[0.8846rem] text-faint">
      Arrow keys move · Alt+Up or Down moves to another line · S sets the start at the playhead · [ or ] nudges it (Shift: the end, Alt: finer) · Enter edits · A or B adds after or before · Delete removes · Space plays from the word
    </p>
    {@render toolbar?.()}
  </div>
  {@render before?.()}
  <!-- svelte-ignore a11y_no_static_element_interactions -->
  <div bind:this={sheet} class="flex flex-1 flex-col justify-center py-2" onkeydown={onKeydown}>
    {#each lines as { line, words } (line)}
      <div class="grid grid-cols-[3.25rem_minmax(0,1fr)] items-baseline gap-x-2 py-[0.2308rem]">
        <span class="tabular select-none text-right text-[0.8462rem] text-faint">{formatTime(words[0].token.startMs)}</span>
        <div class="flex flex-wrap gap-x-[3px] gap-y-1 text-[1.1538rem] leading-6">
          {#each words as { token, index } (token.id)}
            {@const selected = ws.selectedWord === index}
            {@const sung = ws.isBeingSung(token)}
            {@const color = token.rhymeIndex !== null && !isComma(token) && ws.project ? groupColor(ws.project.colorSwatch, token.rhymeIndex) : null}
            <button
              data-word={index}
              style:scroll-margin-top="{barHeight + 8}px"
              tabindex={selected ? 0 : -1}
              aria-pressed={selected}
              class="relative rounded-[3px] px-1 focus:outline-none
                {selected ? 'ring-2 ring-accent' : ''}
                {sung ? 'bg-fg! text-base!' : 'hover:bg-hover'}"
              style:background={mode === "rhymes" && color && !sung ? color : undefined}
              style:color={mode === "rhymes" && color && !sung ? textOn(color) : undefined}
              style:box-shadow={mode === "lyrics" && color ? `inset 0 -2px 0 ${color}` : undefined}
              onclick={() => moveTo(index)}
            >
              {token.text || "(empty)"}
              {#if token.anchored}
                <span class="absolute -right-0.5 -top-0.5 size-1.5 rounded-full bg-focus ring-1 ring-base" title="Start set by hand"></span>
              {/if}
            </button>
          {/each}
        </div>
      </div>
    {/each}
  </div>
</div>

<script lang="ts">
  import { ws } from "#lib/workspace.svelte.ts";
  import { formatTime, groupColor, textOn, type Token } from "#lib/project.ts";

  // "lyrics" shows each word's rhyme color as an underline, for reading;
  // "rhymes" fills words with their color, as in the video
  let { mode, onedit }: { mode: "lyrics" | "rhymes"; onedit: () => void } = $props();

  let sheet: HTMLDivElement;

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

  function onKeydown(event: KeyboardEvent) {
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
        ws.playFromWordOrStop();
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

<!-- svelte-ignore a11y_no_static_element_interactions -->
<div bind:this={sheet} class="py-2" onkeydown={onKeydown}>
  <p class="select-none pb-2 pl-[3.75rem] text-[0.8846rem] text-faint">
    Arrow keys move · Enter edits · A or B adds after or before · Delete removes · Space plays from the word
  </p>
  {#each lines as { line, words } (line)}
    <div class="grid grid-cols-[3.25rem_minmax(0,1fr)] items-baseline gap-x-2 py-[0.2308rem]">
      <span class="tabular select-none text-right text-[0.8462rem] text-faint">{formatTime(words[0].token.startMs)}</span>
      <div class="flex flex-wrap gap-x-[3px] gap-y-1 text-[1.1538rem] leading-6">
        {#each words as { token, index } (token.id)}
          {@const selected = ws.selectedWord === index}
          {@const sung = ws.isBeingSung(token)}
          {@const color = token.rhymeIndex !== null && ws.project ? groupColor(ws.project.colorSwatch, token.rhymeIndex) : null}
          <button
            data-word={index}
            tabindex={selected ? 0 : -1}
            aria-pressed={selected}
            class="rounded-[3px] px-1 focus:outline-none
              {selected ? 'ring-2 ring-accent' : ''}
              {sung ? 'bg-fg! text-base!' : 'hover:bg-hover'}"
            style:background={mode === "rhymes" && color && !sung ? color : undefined}
            style:color={mode === "rhymes" && color && !sung ? textOn(color) : undefined}
            style:box-shadow={mode === "lyrics" && color ? `inset 0 -2px 0 ${color}` : undefined}
            onclick={() => moveTo(index)}
          >
            {token.text || "(empty)"}
          </button>
        {/each}
      </div>
    </div>
  {/each}
</div>

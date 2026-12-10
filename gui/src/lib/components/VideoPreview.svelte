<script lang="ts">
  import { ws } from "#lib/workspace.svelte.ts";
  import { groupColor, type Token } from "#lib/project.ts";

  // Lays the frame out in video pixels and scales it to fit, using the same
  // positions as the engine's subtitles (rsans_ass.cpp). Text is measured by
  // the browser here and by libass there, so widths can differ a little.
  const LEFT_MARGIN = 50;
  const LYRICS_GAP = 75;
  const HEADER_PADDING = 100;
  const FONT_HEIGHT = 1.17; // Line height of a typical font, relative to its size

  let boxWidth = $state(0);
  let boxHeight = $state(0);

  const video = $derived(ws.project?.video ?? { width: 1080, height: 1920, background: "white" });
  const width = $derived(video.width > 0 ? video.width : 1080);
  const height = $derived(video.height > 0 ? video.height : 1920);
  const scale = $derived(Math.min(boxWidth / width, boxHeight / height) || 0);
  // The cover fills the width; until images can be read it's shown square
  const coverHeight = $derived(width);

  const lines = $derived.by(() => {
    const byLine = new Map<number, Token[]>();
    for (const token of ws.tokens) {
      byLine.set(token.lineIndex, [...(byLine.get(token.lineIndex) ?? []), token]);
    }
    return [...byLine.entries()].sort((a, b) => a[0] - b[0]).map(([, tokens]) => tokens);
  });

  const header = $derived(ws.project?.header);
  const layout = $derived(ws.project?.layout);
  const lineHeight = $derived((layout?.fontSize ?? 48) * FONT_HEIGHT);
  const titleHeight = $derived((header?.titleSize ?? 64) * FONT_HEIGHT);

  // In the video, a word's color comes on when it's sung and stays on
  function highlight(token: Token): string | undefined {
    if (token.rhymeIndex === null || ws.playheadMs < token.startMs || !ws.project) {
      return undefined;
    }
    return groupColor(ws.project.colorSwatch, token.rhymeIndex);
  }
</script>

<aside aria-label="Video preview" class="flex h-full flex-col border-l border-line bg-base">
  <div class="flex h-8 shrink-0 items-center justify-between border-b border-line px-3">
    <h2 class="panel-title">Preview</h2>
    <span class="tabular text-[11px] text-faint">{width} × {height}</span>
  </div>
  <div class="flex min-h-0 flex-1 items-center justify-center p-3">
    <div bind:clientWidth={boxWidth} bind:clientHeight={boxHeight} class="flex h-full w-full items-center justify-center overflow-hidden">
      <div class="relative overflow-hidden shadow-lg ring-1 ring-black/40" style:width="{width * scale}px" style:height="{height * scale}px">
        <div
          class="absolute left-0 top-0 origin-top-left overflow-hidden"
          style:width="{width}px"
          style:height="{height}px"
          style:transform="scale({scale})"
          style:background={ws.project ? video.background : "var(--color-raised)"}
        >
          {#if ws.project}
            <div
              class="absolute inset-x-0 top-0 flex items-center justify-center text-[#7d8087]"
              style:height="{coverHeight}px"
              style:background="repeating-linear-gradient(45deg, #3a3d44 0 40px, #33363c 40px 80px)"
              style:font-size="{width * 0.035}px"
            >
              Cover image
            </div>

            <div
              class="absolute left-1/2 -translate-x-1/2 whitespace-nowrap bg-accent text-center font-bold text-black"
              style:top="{coverHeight - titleHeight}px"
              style:padding="0 {HEADER_PADDING}px"
              style:font-family={header?.fontName || undefined}
            >
              <div style:font-size="{header?.titleSize}px" style:line-height={FONT_HEIGHT}>{header?.title || "Title"}</div>
              <div style:font-size="{header?.artistSize}px" style:line-height={FONT_HEIGHT}>{header?.artist || "Artist"}</div>
            </div>

            <div
              class="absolute whitespace-pre font-bold text-black"
              style:left="{LEFT_MARGIN}px"
              style:top="{coverHeight + LYRICS_GAP}px"
              style:font-family={layout?.fontName || undefined}
              style:font-size="{layout?.fontSize}px"
              style:line-height="{lineHeight}px"
            >
              {#each lines as line, lineIndex (lineIndex)}
                <div>{#each line as token, i (token.id)}{#if i > 0}{" "}{/if}<span style:background={highlight(token)}>{token.text}</span>{/each}</div>
              {/each}
            </div>
          {/if}
        </div>
      </div>
    </div>
  </div>
</aside>

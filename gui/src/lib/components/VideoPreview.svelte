<script lang="ts">
  import { invoke, isTauri } from "@tauri-apps/api/core";
  import { fonts, loadPreviewFont } from "#lib/fonts.svelte.ts";
  import { ws } from "#lib/workspace.svelte.ts";
  import { DEFAULT_HEADER_BACKGROUND, groupColor, isComma, type Token } from "#lib/project.ts";
  import { planScroll, scrollOffsetAt } from "#lib/scroll.ts";

  // Lays the frame out in video pixels and scales it to fit, using the same
  // positions as the engine's subtitles (rsans_ass.cpp). Text is measured by
  // the browser here and by libass there, so widths can differ a little.
  const LEFT_MARGIN = 50;
  const LYRICS_GAP = 75;
  const HEADER_PADDING = 100;
  const FONT_HEIGHT = 1.17; // Line height of a typical font, relative to its size, until the font's own is read

  let boxWidth = $state(0);
  let boxHeight = $state(0);

  const video = $derived(ws.project?.video ?? { width: 1080, height: 1920, background: "white" });
  const width = $derived(video.width > 0 ? video.width : 1080);
  const height = $derived(video.height > 0 ? video.height : 1920);
  const scale = $derived(Math.min(boxWidth / width, boxHeight / height) || 0);

  // The cover fills the width, keeping its proportions as the engine does. With no image it's shown square.
  let cover = $state<{ url: string; width: number; height: number } | null>(null);
  let coverFailed = $state(false);
  const media = $derived(ws.project?.header.media ?? "");
  const coverHeight = $derived(cover ? (cover.height * width) / cover.width : width);

  $effect(() => {
    const path = media;
    cover = null;
    coverFailed = false;
    if (!path || !isTauri()) {
      return;
    }
    let stale = false;
    let url: string | undefined;
    (async () => {
      const data = await invoke<ArrayBuffer>("read_cover", { path });
      if (stale) {
        return;
      }
      url = URL.createObjectURL(new Blob([data]));
      const image = new Image();
      image.src = url;
      await image.decode();
      if (!stale) {
        cover = { url, width: image.naturalWidth, height: image.naturalHeight };
      }
    })().catch(() => {
      coverFailed = !stale;
    });
    return () => {
      stale = true;
      if (url) {
        URL.revokeObjectURL(url);
      }
    };
  });

  // Draws with the chosen file, which may not be installed, or else the font's name
  function previewFamily(font: { fontName: string; fontPath: string } | undefined) {
    let loaded = $state<string | null>(null);
    $effect(() => {
      const path = font?.fontPath;
      loaded = null;
      if (path && isTauri()) {
        let stale = false;
        loadPreviewFont(path).then(
          (family) => {
            if (!stale) {
              loaded = family;
            }
          },
          () => {},
        );
        return () => {
          stale = true;
        };
      }
    });
    return {
      get family() {
        return [loaded, font?.fontName].filter(Boolean).map((name) => `"${name}"`).join(", ") || undefined;
      },
    };
  }

  const lines = $derived.by(() => {
    const byLine = new Map<number, Token[]>();
    for (const token of ws.tokens) {
      byLine.set(token.lineIndex, [...(byLine.get(token.lineIndex) ?? []), token]);
    }
    return [...byLine.entries()].sort((a, b) => a[0] - b[0]).map(([, tokens]) => tokens);
  });

  const header = $derived(ws.project?.header);
  const layout = $derived(ws.project?.layout);
  const headerFont = previewFamily({
    get fontName() {
      return header?.fontName ?? "";
    },
    get fontPath() {
      return header?.fontPath ?? "";
    },
  });
  const lyricsFont = previewFamily({
    get fontName() {
      return layout?.fontName ?? "";
    },
    get fontPath() {
      return layout?.fontPath ?? "";
    },
  });
  // The project's line height, in video pixels, as the engine spaces lines. Only a
  // project without one falls back to the font's own height.
  // How tall a line of each font is, relative to its size, as the video draws it
  const headerLineScale = $derived((header && fonts.find(header.fontPath, header.fontName)?.lineScale) || FONT_HEIGHT);
  const lyricsLineScale = $derived((layout && fonts.find(layout.fontPath, layout.fontName)?.lineScale) || FONT_HEIGHT);
  const lineHeight = $derived(layout && layout.lineHeight > 0 ? layout.lineHeight : (layout?.fontSize ?? 48) * lyricsLineScale);
  // The header's lines are as tall as the video's: the box spans them both, and
  // the title sits on the border with the artist below it
  const titleHeight = $derived((header?.titleSize ?? 64) * headerLineScale);
  const headerHeight = $derived(titleHeight + (header?.artistSize ?? 36) * headerLineScale);

  // The header box: fitted to its text with padding either side, or as wide as
  // chosen, and never narrower than the text. It stays centered.
  let headerTextWidth = $state(0);
  const fittedHeaderWidth = $derived(headerTextWidth + 2 * HEADER_PADDING);
  const headerWidth = $derived(header?.width ? Math.max(header.width, headerTextWidth) : fittedHeaderWidth);

  function setHeaderWidth(value: number) {
    if (!ws.project) {
      return;
    }
    const clamped = Math.round(Math.min(width, Math.max(Math.ceil(headerTextWidth), value)));
    if (Math.abs(clamped - fittedHeaderWidth) * scale <= SNAP_PX) {
      delete ws.project.header.width; // Fits the text again as it changes
    } else {
      ws.project.header.width = clamped;
    }
  }

  // The border between the cover and the lyrics. The header sits on it, the
  // cover is cut off at it and the lyrics start below it, as in the video.
  const mediaBottom = $derived(header?.mediaHeight || coverHeight);

  // With more lines than fit, the lyrics scroll as the video's do: shown only
  // between their top and the bottom margin, and moved up with the playhead
  const lyricsTop = $derived(mediaBottom + LYRICS_GAP);
  const scrollPlan = $derived(
    planScroll(
      lines.map((line) => line[0].startMs),
      lyricsTop,
      height,
      lineHeight,
    ),
  );
  const scrollOffset = $derived(scrollPlan.overflows ? scrollOffsetAt(scrollPlan, ws.playheadMs) : 0);
  const minBottom = $derived(Math.ceil(titleHeight)); // Keeps the header's top in the frame
  const SNAP_PX = 6; // Screen pixels from a snap point, such as the cover's own height, that snap to it
  const quarterHeight = $derived(Math.round(height * 0.25)); // The border also snaps to a quarter down

  // An image taller than the space above the border can be moved up within it,
  // as far as its bottom meeting the border. The placeholder can't be.
  const coverOverflow = $derived(cover ? Math.max(0, coverHeight - mediaBottom) : 0);
  const mediaOffset = $derived(Math.min(header?.mediaOffset ?? 0, coverOverflow));

  function setMediaOffset(value: number, overflow = coverOverflow) {
    if (!ws.project) {
      return;
    }
    const clamped = Math.round(Math.min(overflow, Math.max(0, value)));
    if (clamped === 0) {
      delete ws.project.header.mediaOffset;
    } else {
      ws.project.header.mediaOffset = clamped;
    }
  }

  // snap: only when dragged, so the arrow keys can step past a snap point
  function setMediaBottom(value: number, snap = false) {
    if (!ws.project) {
      return;
    }
    let clamped = Math.round(Math.min(height, Math.max(minBottom, value)));
    const near = (point: number) => snap && Math.abs(clamped - point) * scale <= SNAP_PX;
    if (!near(coverHeight) && near(quarterHeight) && quarterHeight >= minBottom) {
      clamped = quarterHeight;
    }
    if (clamped === Math.round(coverHeight) || near(coverHeight)) {
      // Follows the cover again if it's changed, which then shows whole
      delete ws.project.header.mediaHeight;
      delete ws.project.header.mediaOffset;
    } else {
      ws.project.header.mediaHeight = clamped;
      // Keeps what's shown, so moving the border back down doesn't bring back an old position
      if (cover && (ws.project.header.mediaOffset ?? 0) > coverHeight - clamped) {
        setMediaOffset(coverHeight - clamped, Math.max(0, coverHeight - clamped));
      }
    }
  }

  let frame = $state<HTMLDivElement>();
  type Draggable = "border" | "cover" | "header-left" | "header-right";
  let dragging = $state<Draggable | null>(null);
  let grabX = 0; // Where it was grabbed, in video pixels, so nothing jumps to the pointer
  let grabY = 0;
  let grabValue = 0; // The border, offset or header width then

  function pointerX(event: PointerEvent): number {
    const left = frame?.getBoundingClientRect().left ?? 0;
    return (event.clientX - left) / scale;
  }

  function pointerY(event: PointerEvent): number {
    const top = frame?.getBoundingClientRect().top ?? 0;
    return (event.clientY - top) / scale;
  }

  function startDrag(event: PointerEvent, what: Draggable) {
    if (event.button !== 0 || !scale) {
      return;
    }
    event.preventDefault();
    (event.currentTarget as HTMLElement).setPointerCapture(event.pointerId);
    (event.currentTarget as HTMLElement).focus();
    grabX = pointerX(event);
    grabY = pointerY(event);
    grabValue = { border: mediaBottom, cover: mediaOffset, "header-left": headerWidth, "header-right": headerWidth }[what];
    dragging = what;
  }

  function drag(event: PointerEvent) {
    const moved = pointerY(event) - grabY;
    if (dragging === "border") {
      setMediaBottom(grabValue + moved, true);
    } else if (dragging === "cover") {
      setMediaOffset(grabValue - moved); // Dragging down shows more of the top
    } else if (dragging) {
      // Both sides move, so the box stays centered: it grows twice what the edge moves
      const outward = (pointerX(event) - grabX) * (dragging === "header-right" ? 1 : -1);
      setHeaderWidth(grabValue + 2 * outward);
    }
  }

  function onHeaderEdgeKeydown(event: KeyboardEvent, side: "left" | "right") {
    const step = event.shiftKey ? 50 : 10;
    const outward = side === "right" ? "ArrowRight" : "ArrowLeft";
    const inward = side === "right" ? "ArrowLeft" : "ArrowRight";
    if (event.key === outward || event.key === inward) {
      event.preventDefault();
      setHeaderWidth(headerWidth + (event.key === outward ? 2 * step : -2 * step));
    } else if (event.key === "Delete" || event.key === "Backspace") {
      event.preventDefault();
      setHeaderWidth(fittedHeaderWidth);
    }
  }

  function onCoverKeydown(event: KeyboardEvent) {
    const step = event.shiftKey ? 50 : 10;
    const moves: Record<string, () => number> = {
      ArrowUp: () => mediaOffset + step,
      ArrowDown: () => mediaOffset - step,
      Home: () => 0,
      End: () => coverOverflow,
    };
    if (event.key in moves) {
      event.preventDefault();
      setMediaOffset(moves[event.key]());
    }
  }

  function onBorderKeydown(event: KeyboardEvent) {
    const step = event.shiftKey ? 50 : 10;
    const moves: Record<string, () => number> = {
      ArrowUp: () => mediaBottom - step,
      ArrowDown: () => mediaBottom + step,
      Home: () => minBottom,
      End: () => height,
    };
    if (event.key in moves) {
      event.preventDefault();
      setMediaBottom(moves[event.key]());
    } else if (event.key === "Delete" || event.key === "Backspace") {
      event.preventDefault();
      setMediaBottom(coverHeight, true);
    }
  }

  // In the video, a word's color comes on when it's sung and stays on
  function highlight(token: Token): string | undefined {
    if (token.rhymeIndex === null || isComma(token) || ws.playheadMs < token.startMs || !ws.project) {
      return undefined;
    }
    return groupColor(ws.project.colorSwatch, token.rhymeIndex);
  }
</script>

<aside aria-label="Video preview" class="flex h-full flex-col border-l border-line bg-grain">
  <div class="flex h-8 shrink-0 items-center justify-between border-b border-line px-3">
    <h2 class="panel-title">Preview</h2>
    <span class="tabular text-[0.8462rem] text-faint">{width} × {height}</span>
  </div>
  <div class="flex min-h-0 flex-1 items-center justify-center p-3">
    <div bind:clientWidth={boxWidth} bind:clientHeight={boxHeight} class="flex h-full w-full items-center justify-center overflow-hidden">
      <div bind:this={frame} class="relative overflow-hidden shadow-lg ring-1 ring-black/40" style:width="{width * scale}px" style:height="{height * scale}px">
        <div
          class="absolute left-0 top-0 origin-top-left overflow-hidden"
          style:width="{width}px"
          style:height="{height}px"
          style:transform="scale({scale})"
          style:background={ws.project ? video.background : "var(--color-raised)"}
        >
          {#if ws.project}
            {#if cover}
              <div class="absolute inset-x-0 top-0 overflow-hidden" style:height="{Math.min(mediaBottom, coverHeight)}px">
                <img
                  class="max-w-none"
                  src={cover.url}
                  alt=""
                  style:width="{width}px"
                  style:height="{coverHeight}px"
                  style:transform="translateY(-{mediaOffset}px)"
                />
              </div>
            {:else}
              <div
                class="absolute inset-x-0 top-0 flex items-center justify-center text-[#7d8087]"
                style:height="{mediaBottom}px"
                style:background="repeating-linear-gradient(45deg, #3a3d44 0 40px, #33363c 40px 80px)"
                style:font-size="{width * 0.035}px"
              >
                {coverFailed ? "Can't read this image" : "Cover image"}
              </div>
            {/if}

            <div
              class="absolute left-1/2 -translate-x-1/2 whitespace-nowrap text-center text-black"
              style:top="{mediaBottom - titleHeight}px"
              style:width="{headerWidth}px"
              style:background={header?.background || DEFAULT_HEADER_BACKGROUND}
              style:font-family={headerFont.family}
              style:font-weight="normal"
            >
              <!-- Measured, for the width that fits the text -->
              <div class="inline-block" bind:clientWidth={headerTextWidth}>
                <div style:font-size="{header?.titleSize}px" style:line-height={headerLineScale}>{header?.title || "Title"}</div>
                <div style:font-size="{header?.artistSize}px" style:line-height={headerLineScale}>{header?.artist || "Artist"}</div>
              </div>
            </div>

            <!-- Cut off as the video's are, at the lines that fit, when there are more -->
            <div
              class="absolute inset-x-0"
              class:overflow-hidden={scrollPlan.overflows}
              style:top="{lyricsTop}px"
              style:height={scrollPlan.overflows ? `${scrollPlan.visibleLines * lineHeight}px` : undefined}
            >
              <!-- Each line starts at the margin, or is centered on the video -->
              <div
                class="absolute top-0 whitespace-pre text-black"
                class:text-center={layout?.align === "center"}
                style:left="{layout?.align === 'center' ? 0 : LEFT_MARGIN}px"
                style:width={layout?.align === "center" ? `${width}px` : undefined}
                style:transform={scrollOffset ? `translateY(${-scrollOffset * lineHeight}px)` : undefined}
                style:font-family={lyricsFont.family}
                style:font-weight="normal"
                style:font-size="{layout?.fontSize}px"
                style:line-height="{lineHeight}px"
              >
                {#each lines as line, lineIndex (lineIndex)}
                  <div>{#each line as token, i (token.id)}{#if i > 0}{" "}{/if}<span style:background={highlight(token)}>{token.text}</span>{/each}</div>
                {/each}
              </div>
            </div>
          {/if}
        </div>

        {#if dragging === "border" && quarterHeight >= minBottom}
          <!-- Where the border snaps to a quarter of the way down -->
          <div
            class="pointer-events-none absolute inset-x-0 border-t border-dashed transition-colors
              {Math.round(mediaBottom) === quarterHeight ? 'border-accent' : 'border-white/40'}"
            style:top="{quarterHeight * scale}px"
          ></div>
        {/if}

        {#if ws.project && scale && coverOverflow > 0}
          <div
            role="slider"
            tabindex="0"
            aria-label="Position of the cover"
            aria-orientation="vertical"
            aria-valuemin={0}
            aria-valuemax={Math.round(coverOverflow)}
            aria-valuenow={Math.round(mediaOffset)}
            aria-valuetext="Moved up {Math.round(mediaOffset)} pixels"
            title="Drag to move the cover up or down. Double-click to show its top."
            class="absolute inset-x-0 top-0 touch-none focus:outline-none focus-visible:ring-2 focus-visible:ring-inset focus-visible:ring-accent
              {dragging === 'cover' ? 'cursor-grabbing' : 'cursor-grab'}"
            style:height="{mediaBottom * scale}px"
            onpointerdown={(event) => startDrag(event, "cover")}
            onpointermove={drag}
            onpointerup={() => (dragging = null)}
            onpointercancel={() => (dragging = null)}
            ondblclick={() => setMediaOffset(0)}
            onkeydown={onCoverKeydown}
          ></div>
        {/if}

        {#if ws.project && scale}
          {#each ["left", "right"] as const as side (side)}
            <div
              role="slider"
              tabindex="0"
              aria-label="Width of the header, from its {side} edge"
              aria-orientation="horizontal"
              aria-valuemin={Math.ceil(headerTextWidth)}
              aria-valuemax={width}
              aria-valuenow={Math.round(headerWidth)}
              aria-valuetext="{Math.round(headerWidth)} pixels wide{header?.width ? '' : ', fitted to the text'}"
              title="Drag to widen or narrow the header. Double-click to fit it to the text."
              class="group absolute w-3 -translate-x-1/2 cursor-col-resize touch-none focus:outline-none"
              style:left="{(width / 2 + (side === 'right' ? 1 : -1) * (headerWidth / 2)) * scale}px"
              style:top="{(mediaBottom - titleHeight) * scale}px"
              style:height="{headerHeight * scale}px"
              onpointerdown={(event) => startDrag(event, side === "left" ? "header-left" : "header-right")}
              onpointermove={drag}
              onpointerup={() => (dragging = null)}
              onpointercancel={() => (dragging = null)}
              ondblclick={() => setHeaderWidth(fittedHeaderWidth)}
              onkeydown={(event) => onHeaderEdgeKeydown(event, side)}
            >
              <div
                class="pointer-events-none absolute inset-y-0 left-1/2 w-0.5 -translate-x-1/2 bg-white ring-1 ring-black/50 transition-opacity
                  {dragging === `header-${side}` ? 'opacity-100' : 'opacity-0 group-hover:opacity-70 group-focus-visible:opacity-100'}"
              ></div>
            </div>
          {/each}

          <!-- Outside the scaled frame, so they stay easy to grab however small the preview is.
               The border comes last, to be on top where the two meet. -->
          <div
            role="slider"
            tabindex="0"
            aria-label="Border between the cover and the lyrics"
            aria-orientation="vertical"
            aria-valuemin={minBottom}
            aria-valuemax={height}
            aria-valuenow={Math.round(mediaBottom)}
            aria-valuetext="{Math.round(mediaBottom)} pixels from the top{header?.mediaHeight ? '' : ', the cover\'s own height'}"
            title="Drag to move the border between the cover and the lyrics. Double-click to reset."
            class="group absolute inset-x-0 h-3 -translate-y-1/2 cursor-row-resize touch-none focus:outline-none"
            style:top="{mediaBottom * scale}px"
            onpointerdown={(event) => startDrag(event, "border")}
            onpointermove={drag}
            onpointerup={() => (dragging = null)}
            onpointercancel={() => (dragging = null)}
            ondblclick={() => setMediaBottom(coverHeight, true)}
            onkeydown={onBorderKeydown}
          >
            <div
              class="pointer-events-none absolute inset-x-0 top-1/2 h-0.5 -translate-y-1/2 bg-accent transition-opacity
                {dragging === 'border' ? 'opacity-100' : 'opacity-0 group-hover:opacity-70 group-focus-visible:opacity-100'}"
            ></div>
          </div>
        {/if}
      </div>
    </div>
  </div>
</aside>

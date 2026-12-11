<script lang="ts">
  import { flushSync } from "svelte";
  import { ws } from "#lib/workspace.svelte.ts";
  import { formatTime, groupColor, isComma, textOn } from "#lib/project.ts";
  import Icon from "./Icon.svelte";

  const EMPTY_SECONDS = 60;

  // Zoom, as pixels per second of song: from a whole song at a glance to the
  // gaps between syllables
  const DEFAULT_ZOOM = 48;
  const MIN_ZOOM = 2;
  const MAX_ZOOM = 800;
  const ZOOM_STEP = 1.5; // Per press of a zoom button or key
  const MIN_TICK_GAP_PX = 72; // Ruler labels stay at least this far apart
  const TICK_STEPS_S = [0.1, 0.25, 0.5, 1, 2, 5, 10, 15, 30, 60, 120, 300];

  let scroller = $state<HTMLDivElement>();
  let pxPerSecond = $state(DEFAULT_ZOOM);

  const seconds = $derived(ws.durationMs > 0 ? ws.durationMs / 1000 : EMPTY_SECONDS);
  const trackWidth = $derived(seconds * pxPerSecond);
  // The ruler's spacing: the closest that keeps its labels apart
  const tickStep = $derived(TICK_STEPS_S.find((step) => step * pxPerSecond >= MIN_TICK_GAP_PX) ?? TICK_STEPS_S[TICK_STEPS_S.length - 1]);
  const ticks = $derived(Array.from({ length: Math.floor(seconds / tickStep) + 1 }, (_, i) => Math.round(i * tickStep * 1000)));
  const canPlay = $derived(ws.canPlay);

  function seekFromPointer(event: MouseEvent) {
    const track = event.currentTarget as HTMLElement;
    const x = event.clientX - track.getBoundingClientRect().left;
    ws.seek((x / pxPerSecond) * 1000);
  }

  function clampZoom(value: number): number {
    return Math.min(Math.max(value, MIN_ZOOM), MAX_ZOOM);
  }

  // The buttons and keys zoom around the playhead if it's in view, else the middle
  function defaultAnchor(): number {
    if (!scroller) {
      return 0;
    }
    const playheadX = (ws.playheadMs / 1000) * pxPerSecond - scroller.scrollLeft;
    return playheadX >= 0 && playheadX <= scroller.clientWidth ? playheadX : scroller.clientWidth / 2;
  }

  // Zooms so the moment `anchorX` pixels into the visible timeline stays put.
  // The new width is applied at once, so the next wheel event of a quick
  // scroll or pinch starts from where this one left the timeline.
  function zoomTo(value: number, anchorX?: number) {
    const next = clampZoom(value);
    if (!scroller || next === pxPerSecond) {
      return;
    }
    const x = anchorX ?? defaultAnchor();
    const anchorSeconds = (scroller.scrollLeft + x) / pxPerSecond;
    flushSync(() => {
      pxPerSecond = next;
    });
    scroller.scrollLeft = anchorSeconds * next - x;
  }

  // The whole song in view
  function fit() {
    if (scroller) {
      pxPerSecond = clampZoom((scroller.clientWidth - 8) / seconds);
      scroller.scrollLeft = 0;
    }
  }

  // Ctrl+scroll (and pinching a touchpad, which arrives as one) zooms around
  // the pointer; scrolling without Ctrl moves along the timeline. Added by hand
  // so it can stop the page scrolling, which a passive listener can't.
  $effect(() => {
    const element = scroller;
    if (!element) {
      return;
    }
    const onWheel = (event: WheelEvent) => {
      if (event.ctrlKey || event.metaKey) {
        event.preventDefault();
        const x = event.clientX - element.getBoundingClientRect().left;
        zoomTo(pxPerSecond * Math.exp(-event.deltaY * 0.0025), x);
      } else if (Math.abs(event.deltaY) > Math.abs(event.deltaX)) {
        event.preventDefault();
        element.scrollLeft += event.deltaY;
      }
    };
    element.addEventListener("wheel", onWheel, { passive: false });
    return () => element.removeEventListener("wheel", onWheel);
  });

  // Ctrl+= and Ctrl+- zoom in and out, Ctrl+0 shows the whole song
  function onKeydown(event: KeyboardEvent) {
    if (!(event.ctrlKey || event.metaKey) || event.altKey) {
      return;
    }
    if (event.key === "=" || event.key === "+") {
      event.preventDefault();
      zoomTo(pxPerSecond * ZOOM_STEP);
    } else if (event.key === "-" || event.key === "_") {
      event.preventDefault();
      zoomTo(pxPerSecond / ZOOM_STEP);
    } else if (event.key === "0") {
      event.preventDefault();
      fit();
    }
  }

  // Keeps the playhead in view while the song plays
  $effect(() => {
    const x = (ws.playheadMs / 1000) * pxPerSecond;
    if (scroller && ws.playback === "playing") {
      const { scrollLeft, clientWidth } = scroller;
      if (x < scrollLeft || x > scrollLeft + clientWidth - 40) {
        scroller.scrollLeft = Math.max(0, x - 40);
      }
    }
  });
</script>

<svelte:window onkeydown={onKeydown} />

<section aria-label="Playback and timeline" class="flex h-[6rem] shrink-0 select-none border-t border-line bg-panel">
  <div class="flex shrink-0 flex-col justify-center gap-1.5 border-r border-line px-2.5">
    <div class="flex items-center gap-1">
      <button
        class="btn btn-icon"
        disabled={!canPlay}
        aria-label={ws.playback === "playing" || ws.audioLoading ? "Pause" : "Play"}
        onclick={() => ws.togglePlayback()}
      >
        <Icon name={ws.playback === "playing" || ws.audioLoading ? "pause" : "play"} />
      </button>
      <button class="btn btn-icon" disabled={!canPlay || ws.playback === "stopped"} aria-label="Stop" onclick={() => ws.stopPlayback()}>
        <Icon name="stop" />
      </button>
      <span class="mx-1 h-5 w-px bg-line"></span>
      <button class="btn btn-icon" disabled={pxPerSecond <= MIN_ZOOM} aria-label="Zoom out" title="Zoom out (Ctrl+-)" onclick={() => zoomTo(pxPerSecond / ZOOM_STEP)}>
        <Icon name="minus" />
      </button>
      <button class="btn btn-icon" disabled={pxPerSecond >= MAX_ZOOM} aria-label="Zoom in" title="Zoom in (Ctrl+=)" onclick={() => zoomTo(pxPerSecond * ZOOM_STEP)}>
        <Icon name="plus" />
      </button>
      <button class="btn px-2!" title="Show the whole song (Ctrl+0)" onclick={fit}>Fit</button>
    </div>
    <div class="tabular text-[0.9231rem] text-dim">
      {#if ws.audioLoading}
        Loading audio…
      {:else}
        <span class="text-fg">{formatTime(ws.playheadMs)}</span> / {formatTime(ws.durationMs)}
      {/if}
    </div>
  </div>

  <div bind:this={scroller} class="relative min-w-0 flex-1 overflow-x-auto overflow-y-hidden">
    <div class="relative h-full" style:width="{trackWidth}px" style:min-width="100%">
      <!-- The ruler and lane are also reachable by keyboard through the words on the Lyrics step -->
      <!-- svelte-ignore a11y_click_events_have_key_events, a11y_no_static_element_interactions -->
      <div class="absolute inset-x-0 top-0 h-5 border-b border-line" onclick={seekFromPointer}>
        {#each ticks as ms (ms)}
          <span class="tabular absolute top-0 h-full border-l border-line pl-1 text-[0.7692rem] leading-5 text-faint" style:left="{(ms / 1000) * pxPerSecond}px">
            {tickStep < 1 ? formatTime(ms, true) : formatTime(ms)}
          </span>
        {/each}
      </div>

      <!-- svelte-ignore a11y_click_events_have_key_events, a11y_no_static_element_interactions -->
      <div class="absolute inset-x-0 bottom-0 top-5" onclick={seekFromPointer}>
        {#if ws.project}
          {#each ws.tokens as token, index (token.id)}
            {@const color = token.rhymeIndex !== null && !isComma(token) ? groupColor(ws.project.colorSwatch, token.rhymeIndex) : null}
            <button
              tabindex="-1"
              title={token.anchored ? `${token.text} (start set by hand)` : token.text}
              class="absolute top-3 flex h-7 items-center overflow-hidden whitespace-nowrap rounded-[2px] px-1 text-[0.8077rem] {ws.selectedWord === index ? 'outline-2 outline-accent' : ''} {color ? '' : 'bg-hover text-fg'} {token.anchored ? 'border-l-2 border-focus' : ''}"
              style:left="{(token.startMs / 1000) * pxPerSecond}px"
              style:width="{Math.max(((token.endMs - token.startMs) / 1000) * pxPerSecond, 2)}px"
              style:background={color}
              style:color={color ? textOn(color) : undefined}
              onclick={(event) => {
                event.stopPropagation();
                ws.selectWord(index);
                ws.seek(token.startMs);
              }}
            >
              {token.text}
            </button>
          {/each}
        {/if}
      </div>

      {#if ws.project && ws.durationMs > 0}
        <div class="pointer-events-none absolute inset-y-0 w-px bg-accent-strong" style:left="{(ws.playheadMs / 1000) * pxPerSecond}px"></div>
      {/if}
    </div>
  </div>
</section>

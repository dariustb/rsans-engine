<script lang="ts">
  import { ws } from "#lib/workspace.svelte.ts";
  import { formatTime, groupColor, textOn } from "#lib/project.ts";
  import Icon from "./Icon.svelte";

  const PX_PER_SECOND = 48;
  const EMPTY_SECONDS = 60;

  let scroller = $state<HTMLDivElement>();

  const seconds = $derived(ws.durationMs > 0 ? ws.durationMs / 1000 : EMPTY_SECONDS);
  const trackWidth = $derived(seconds * PX_PER_SECOND);
  const ticks = $derived(Array.from({ length: Math.floor(seconds / 5) + 1 }, (_, i) => i * 5));
  const canPlay = $derived(ws.canPlay);

  function seekFromPointer(event: MouseEvent) {
    const track = event.currentTarget as HTMLElement;
    const x = event.clientX - track.getBoundingClientRect().left;
    ws.seek((x / PX_PER_SECOND) * 1000);
  }

  // Keeps the playhead in view while the song plays
  $effect(() => {
    const x = (ws.playheadMs / 1000) * PX_PER_SECOND;
    if (scroller && ws.playback === "playing") {
      const { scrollLeft, clientWidth } = scroller;
      if (x < scrollLeft || x > scrollLeft + clientWidth - 40) {
        scroller.scrollLeft = Math.max(0, x - 40);
      }
    }
  });
</script>

<section aria-label="Playback and timeline" class="flex h-[6rem] shrink-0 select-none border-t border-line bg-panel">
  <div class="flex w-44 shrink-0 flex-col justify-center gap-1.5 border-r border-line px-2.5">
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
        {#each ticks as tick (tick)}
          <span class="tabular absolute top-0 h-full border-l border-line pl-1 text-[0.7692rem] leading-5 text-faint" style:left="{tick * PX_PER_SECOND}px">
            {formatTime(tick * 1000)}
          </span>
        {/each}
      </div>

      <!-- svelte-ignore a11y_click_events_have_key_events, a11y_no_static_element_interactions -->
      <div class="absolute inset-x-0 bottom-0 top-5" onclick={seekFromPointer}>
        {#if ws.project}
          {#each ws.tokens as token, index (token.id)}
            {@const color = token.rhymeIndex !== null ? groupColor(ws.project.colorSwatch, token.rhymeIndex) : null}
            <button
              tabindex="-1"
              title={token.text}
              class="absolute top-3 flex h-7 items-center overflow-hidden whitespace-nowrap rounded-[2px] px-1 text-[0.8077rem] {ws.selectedWord === index ? 'outline-2 outline-accent' : ''} {color ? '' : 'bg-hover text-fg'}"
              style:left="{(token.startMs / 1000) * PX_PER_SECOND}px"
              style:width="{Math.max(((token.endMs - token.startMs) / 1000) * PX_PER_SECOND, 2)}px"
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
        <div class="pointer-events-none absolute inset-y-0 w-px bg-accent-strong" style:left="{(ws.playheadMs / 1000) * PX_PER_SECOND}px"></div>
      {/if}
    </div>
  </div>
</section>

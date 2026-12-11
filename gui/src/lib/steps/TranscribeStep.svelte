<script lang="ts">
  import RunPanel from "#lib/components/RunPanel.svelte";
  import { ws } from "#lib/workspace.svelte.ts";
</script>

<!-- Centered in the step's area, and scrolls from the top if it outgrows it -->
<div class="mx-auto flex min-h-full max-w-2xl flex-col justify-center gap-3 p-6">
  <div>
    <h1 class="text-lg font-semibold">Transcribe the song</h1>
    <p class="mt-1 text-dim">Whisper listens to the vocals and writes down each word with when it's sung. Everything stays on this computer.</p>
  </div>

  <div class="flex gap-2">
    <button class="btn btn-primary" disabled={!ws.canRun("analyze")} onclick={() => ws.start("analyze")}>
      {ws.tokens.length > 0 ? "Transcribe again" : "Transcribe"}
    </button>
    <button class="btn" disabled={ws.tokens.length === 0 || ws.running} onclick={() => ws.resetTimings()}>Reset timings</button>
  </div>
  {#if ws.tokens.length > 0}
    <p class="-mt-1 text-[0.8846rem] text-faint">Reset timings keeps the words but spreads them evenly across the song, to sync by hand on the Lyrics step.</p>
  {/if}

  <RunPanel kinds={["analyze"]} />
</div>

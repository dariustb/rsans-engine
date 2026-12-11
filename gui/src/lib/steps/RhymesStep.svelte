<script lang="ts">
  import LyricSheet from "#lib/components/LyricSheet.svelte";
  import RunPanel from "#lib/components/RunPanel.svelte";
  import { ws } from "#lib/workspace.svelte.ts";
  import NoWords from "./NoWords.svelte";

  let { onedit }: { onedit: () => void } = $props();
</script>

{#if ws.tokens.length === 0}
  <NoWords />
{:else}
  <div class="flex flex-col gap-3 p-3">
    <div class="flex flex-wrap items-center gap-3">
      <button class="btn btn-primary" disabled={!ws.canRun("rhyme")} onclick={() => ws.start("rhyme")}>
        {ws.hasRhymes ? "Detect rhymes again" : "Detect rhymes"}
      </button>
      <button class="btn" disabled={!ws.hasRhymes || ws.running} onclick={() => ws.clearRhymes()}>Remove all rhymes</button>
      {#if ws.rhymesOutOfDate}
        <p class="text-warn">Words have changed since rhymes were detected.</p>
      {:else if ws.hasRhymes}
        <p class="text-dim">Detecting again replaces groups you've set by hand.</p>
      {/if}
    </div>
    <RunPanel kinds={["rhyme"]} />
    <LyricSheet mode="rhymes" {onedit} />
  </div>
{/if}

<script lang="ts">
  import LyricSheet from "#lib/components/LyricSheet.svelte";
  import { ws } from "#lib/workspace.svelte.ts";
  import NoWords from "./NoWords.svelte";

  let { onedit }: { onedit: () => void } = $props();
</script>

{#if ws.tokens.length === 0}
  <NoWords />
{:else}
  <div class="flex min-h-full flex-col px-3">
    <LyricSheet mode="lyrics" {onedit} />
  </div>
{/if}

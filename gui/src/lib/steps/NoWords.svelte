<script lang="ts">
  import { ws } from "#lib/workspace.svelte.ts";
</script>

<div class="flex h-full flex-col items-center justify-center gap-3 p-6 text-center">
  <p class="text-dim">No words yet. Transcribe the song to get them.</p>
  <button class="btn" onclick={() => ws.goToStep("transcribe")}>Go to Transcribe</button>
</div>

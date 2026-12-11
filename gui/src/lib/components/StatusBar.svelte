<script lang="ts">
  import { ws } from "#lib/workspace.svelte.ts";
</script>

<footer class="flex h-6 shrink-0 select-none items-center justify-between gap-4 border-t border-line bg-panel px-2.5 text-[0.8846rem] text-dim">
  <div class="min-w-0 truncate" role="status">
    {#if ws.notice}
      <span class="text-fg">{ws.notice}</span>
    {:else if ws.project}
      {ws.project.video.width} × {ws.project.video.height}
      {#if ws.tokens.length > 0}
        · {ws.tokens.length} words on {ws.lineCount} lines
        {#if ws.groups.length > 0}· {ws.groups.length} rhyme groups{/if}
      {/if}
    {:else}
      No project open
    {/if}
  </div>

  <div class="flex shrink-0 items-center gap-3">
    {#if ws.run && ws.running}
      <div class="flex items-center gap-2">
        <span>{ws.run.label}{ws.run.status === "paused" ? " (paused)" : ""}</span>
        <span class="h-1 w-24 overflow-hidden rounded-full bg-raised">
          <span class="block h-full bg-accent transition-[width] duration-500" style:width="{ws.run.fraction * 100}%"></span>
        </span>
      </div>
    {/if}
    {#if !ws.engineConnected}
      <span class="text-warn" title="Runs show the design with a sample song. No files are read or written.">
        Engine not connected: runs are simulated
      </span>
    {/if}
  </div>
</footer>

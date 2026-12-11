<script lang="ts">
  import { onMount } from "svelte";
  import Icon from "#lib/components/Icon.svelte";
  import RunPanel from "#lib/components/RunPanel.svelte";
  import { formatTime, type ProjectFile } from "#lib/project.ts";
  import { ws } from "#lib/workspace.svelte.ts";

  const project = $derived(ws.project as ProjectFile);
  const subtitlePath = $derived(ws.exportPath.replace(/\.[^./]*$/, "") + ".ass");

  // A suggested name from the project, until one's been chosen
  onMount(() => {
    ws.exportPath ||= ws.suggestedExportPath();
  });
</script>

<!-- Centered in the step's area, and scrolls from the top if it outgrows it -->
<div class="mx-auto flex min-h-full max-w-2xl flex-col justify-center gap-3 p-6">
  <div>
    <h1 class="text-lg font-semibold">Export the video</h1>
    <p class="mt-1 text-dim">Renders an MP4 with the song, the cover and the lyrics burned in.</p>
  </div>

  <dl class="grid grid-cols-[7rem_minmax(0,1fr)] gap-y-1 rounded border border-line bg-card px-3 py-2">
    <dt class="text-dim">Size</dt>
    <dd class="tabular">{project.video.width} × {project.video.height}</dd>
    <dt class="text-dim">Length</dt>
    <dd class="tabular">{ws.durationMs > 0 ? formatTime(ws.durationMs) : "Measured from the audio"}</dd>
    <dt class="text-dim">Lyrics</dt>
    <dd class="tabular">{ws.tokens.length} words, {ws.groups.length} rhyme groups</dd>
  </dl>

  <div>
    <label for="export-path" class="mb-1 block text-dim">Save video as</label>
    <div class="flex gap-1.5">
      <input id="export-path" class="input font-mono text-[0.9231rem]" spellcheck="false" bind:value={ws.exportPath} placeholder="song.mp4" />
      <button class="btn" onclick={() => ws.chooseExportPath()}>Browse…</button>
    </div>
    {#if ws.exportPath}
      <p class="mt-1 text-[0.8846rem] text-faint">Subtitles are saved beside it as <span class="font-mono">{subtitlePath}</span></p>
    {/if}
  </div>

  <div class="flex gap-2">
    <button class="btn btn-primary" disabled={!ws.canRun("export")} onclick={() => ws.start("export")}>Export video</button>
    <button class="btn" disabled={!ws.canRun("full")} onclick={() => ws.start("full")}>Full run</button>
  </div>
  <p class="-mt-1 text-[0.8846rem] text-faint">Full run transcribes, detects rhymes and exports in one go, replacing any corrections.</p>

  {#if ws.exported && ws.engineConnected && ws.exportedPath}
    <section class="flex items-center gap-3 rounded border border-ok/50 bg-ok/10 px-3 py-3" role="status" aria-label="Export finished">
      <span class="flex size-9 shrink-0 items-center justify-center rounded-full bg-ok text-black">
        <Icon name="check" size={18} />
      </span>
      <div class="min-w-0 flex-1">
        <p class="font-semibold">Export finished</p>
        <p class="truncate font-mono text-[0.8846rem] text-dim" title={ws.exportedPath}>{ws.exportedPath}</p>
      </div>
      <button class="btn btn-primary shrink-0" onclick={() => ws.openExportedVideo()}>
        <Icon name="play" size={12} /> Watch video
      </button>
    </section>
  {/if}

  <RunPanel kinds={["export", "full"]} />

  {#if ws.run?.status === "done" && ws.exported && !ws.engineConnected}
    <p class="text-warn">This run was simulated, so no video was written.</p>
  {/if}
</div>

<script lang="ts">
  import { onMount } from "svelte";
  import Icon from "#lib/components/Icon.svelte";
  import RunPanel from "#lib/components/RunPanel.svelte";
  import { previewFamily } from "#lib/fonts.svelte.ts";
  import { canvasMeasure, lyricLines, roomForLine, wideLines } from "#lib/line-fit.ts";
  import { formatTime, type ProjectFile } from "#lib/project.ts";
  import { ws } from "#lib/workspace.svelte.ts";

  const project = $derived(ws.project as ProjectFile);
  const subtitlePath = $derived(ws.exportPath.replace(/\.[^./]*$/, "") + ".ass");

  // Lines the video will cut off at its edge, measured in the lyrics' font as
  // the preview draws it
  const lyricsFont = previewFamily({
    get fontName() {
      return ws.project?.layout.fontName ?? "";
    },
    get fontPath() {
      return ws.project?.layout.fontPath ?? "";
    },
  });
  const tooWide = $derived.by(() => {
    const { video, layout } = project;
    if (!lyricsFont.family || !(layout.fontSize > 0) || !(video.width > 0)) {
      return [];
    }
    const measure = canvasMeasure(lyricsFont.family, layout.fontSize);
    return wideLines(lyricLines(ws.tokens), measure, roomForLine(video.width, layout.align));
  });

  function showLine(firstWord: number) {
    ws.selectWord(firstWord);
    ws.goToStep("lyrics");
  }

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

  {#if tooWide.length > 0}
    <section class="rounded border border-warn/50 bg-warn/10 px-3 py-2" aria-label="Lines too wide for the video">
      <p class="font-semibold text-warn">
        {tooWide.length === 1 ? "A line is" : `${tooWide.length} lines are`} wider than the video, and will be cut off at its edge
      </p>
      <p class="mt-0.5 text-[0.8846rem] text-dim">Move some of its words to the next line (Alt+Down on a word), or make the lyrics smaller.</p>
      <ul class="mt-2 grid gap-1">
        {#each tooWide as line (line.number)}
          <li class="flex items-center gap-3">
            <span class="tabular w-14 shrink-0 text-dim">Line {line.number}</span>
            <span class="min-w-0 flex-1 truncate" title={line.text}>{line.text}</span>
            <span class="tabular shrink-0 text-faint">{line.overBy} px over</span>
            <button class="btn shrink-0" onclick={() => showLine(line.firstWord)}>Show</button>
          </li>
        {/each}
      </ul>
    </section>
  {/if}

  <div class="flex gap-2">
    <button class="btn btn-primary" disabled={!ws.canRun("export")} onclick={() => ws.start("export")}>Export video</button>
  </div>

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

  <RunPanel kinds={["export"]} />

  {#if ws.run?.status === "done" && ws.exported && !ws.engineConnected}
    <p class="text-warn">This run was simulated, so no video was written.</p>
  {/if}
</div>

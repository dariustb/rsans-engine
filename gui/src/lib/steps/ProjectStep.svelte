<script lang="ts">
  import Field from "#lib/components/Field.svelte";
  import FontPicker from "#lib/components/FontPicker.svelte";
  import Icon from "#lib/components/Icon.svelte";
  import PathInput from "#lib/components/PathInput.svelte";
  import { sampleProject } from "#lib/engine-simulated.ts";
  import { DEFAULT_HEADER_BACKGROUND, DEFAULT_TEXT_COLOR, defaultProject, type ProjectFile } from "#lib/project.ts";
  import { folderOf, formatSize, modelLabel, ws } from "#lib/workspace.svelte.ts";

  const project = $derived(ws.project as ProjectFile);

  // Shown in empty boxes as examples of what goes there
  const sample = sampleProject();

  // The models offered: whisper.cpp's main ones, or all with "Show all", and
  // always the project's own
  let showAllModels = $state(false);
  const chosenModel = $derived(ws.chosenModel);

  // The color picker shows #rrggbb; a project may name its background instead
  // (an FFmpeg name like "white", the same as the web's for common colors)
  function pickerColor(color: string): string {
    if (/^#[0-9a-f]{6}$/i.test(color)) {
      return color;
    }
    const context = document.createElement("canvas").getContext("2d");
    if (!context) {
      return "#ffffff";
    }
    context.fillStyle = "#ffffff"; // Kept if the name isn't a color the browser knows
    context.fillStyle = color;
    return /^#[0-9a-f]{6}$/i.test(context.fillStyle) ? context.fillStyle : "#ffffff";
  }
  const offeredModels = $derived(ws.models.filter((model) => showAllModels || model.main || model === chosenModel));

  const IMAGE = { name: "Images", extensions: ["png", "jpg", "jpeg", "bmp", "gif", "tga"] };
  const AUDIO = { name: "Audio", extensions: ["wav", "flac", "ogg", "opus", "mp3", "aiff", "aif"] };

  const SECTION = "rounded border border-line bg-card p-3";
  const HEADING = "panel-title mb-1.5";
</script>

<!-- A color that can be left out for its default: a picker, its value, and Reset once it's chosen -->
{#snippet optionalColor(
  { id, invalid, describedBy }: { id: string; invalid: boolean; describedBy: string | undefined },
  owner: Record<string, unknown>,
  key: string,
  fallback: string,
)}
  {@const chosen = typeof owner[key] === "string" && owner[key] !== "" ? (owner[key] as string) : null}
  <div class="flex items-center gap-2">
    <input
      {id}
      type="color"
      class="h-8 w-11 cursor-default rounded border border-line-strong bg-transparent"
      aria-invalid={invalid}
      aria-describedby={describedBy}
      bind:value={() => chosen ?? fallback, (color) => (owner[key] = color)}
    />
    <span class="tabular font-mono text-[0.9231rem] text-dim">{(chosen ?? fallback).toUpperCase()}</span>
    {#if chosen}
      <button class="btn ml-auto" onclick={() => delete owner[key]}>Reset</button>
    {/if}
  </div>
{/snippet}

<div class="grid gap-3 p-3 min-[1500px]:grid-cols-2">
  <section class={SECTION}>
    <h2 class={HEADING}>Song</h2>
    <Field label="Title" field="header.title">
      {#snippet children({ id, invalid, describedBy })}
        <input {id} class="input" placeholder={sample.header.title} bind:value={project.header.title} aria-invalid={invalid} aria-describedby={describedBy} />
      {/snippet}
    </Field>
    <Field label="Artist" field="header.artist">
      {#snippet children({ id, invalid, describedBy })}
        <input {id} class="input" placeholder={sample.header.artist} bind:value={project.header.artist} aria-invalid={invalid} aria-describedby={describedBy} />
      {/snippet}
    </Field>
    <Field
      label="Audio file"
      field="audio.path"
      hint={project.audio.length ? `${project.audio.length.toFixed(1)} seconds` : "WAV, FLAC, OGG, Opus, MP3 or AIFF"}
    >
      {#snippet children({ id, invalid, describedBy })}
        <PathInput {id} {invalid} {describedBy} placeholder={sample.audio.path} title="Choose the audio file" filter={AUDIO} bind:value={project.audio.path} />
      {/snippet}
    </Field>
    <Field label="Cover image" field="header.media" hint="PNG, JPEG, BMP, GIF or TGA">
      {#snippet children({ id, invalid, describedBy })}
        <PathInput {id} {invalid} {describedBy} placeholder={sample.header.media} title="Choose a cover image" filter={IMAGE} bind:value={project.header.media} />
      {/snippet}
    </Field>
    <FontPicker bind:font={project.header} field="header" label="Header" />
    <div class="grid grid-cols-2 gap-x-3">
      <Field label="Title size" field="header.titleSize">
        {#snippet children({ id, invalid, describedBy })}
          <input {id} type="number" min="1" class="input tabular" placeholder={String(sample.header.titleSize)} bind:value={project.header.titleSize} aria-invalid={invalid} aria-describedby={describedBy} />
        {/snippet}
      </Field>
      <Field label="Artist size" field="header.artistSize">
        {#snippet children({ id, invalid, describedBy })}
          <input {id} type="number" min="1" class="input tabular" placeholder={String(sample.header.artistSize)} bind:value={project.header.artistSize} aria-invalid={invalid} aria-describedby={describedBy} />
        {/snippet}
      </Field>
    </div>
    <Field label="Header color" field="header.background" hint="The box behind the title and artist">
      {#snippet children(field)}
        {@render optionalColor(field, project.header, "background", DEFAULT_HEADER_BACKGROUND)}
      {/snippet}
    </Field>
    <Field label="Header text" field="header.textColor" hint="The title and artist">
      {#snippet children(field)}
        {@render optionalColor(field, project.header, "textColor", DEFAULT_TEXT_COLOR)}
      {/snippet}
    </Field>
  </section>

  <div class="grid content-start gap-3">
    <section class={SECTION}>
      <h2 class={HEADING}>Transcription</h2>
      <Field label="Whisper model" field="model.path" hint="Larger models are more accurate but slower.">
        {#snippet children({ id, invalid, describedBy })}
          <!-- The path goes onto its own line when there isn't room for both -->
          <div class="flex flex-wrap items-center gap-1.5">
            <select
              class="input w-52! shrink-0"
              aria-label="Choose a Whisper model"
              disabled={ws.models.length === 0}
              value={chosenModel?.name ?? ""}
              onchange={(event) => {
                const select = event.currentTarget;
                if (select.value) {
                  ws.chooseModel(select.value);
                }
                // "Other file" stays on the project's model: its path is chosen in the box beside
                select.value = chosenModel?.name ?? "";
              }}
            >
              <option value="">Other file</option>
              {#each offeredModels as model (model.name)}
                <option value={model.name}>{modelLabel(model)}</option>
              {/each}
            </select>
            {#if chosenModel && !chosenModel.installed && !(ws.modelDownloading && ws.download?.name === chosenModel.name)}
              <button
                class="btn btn-primary shrink-0"
                disabled={ws.modelDownloading}
                title={ws.modelDownloading
                  ? "Wait for the model that's downloading, or cancel it first"
                  : `Download ${chosenModel.name} into ${folderOf(chosenModel.path) ?? "the engine's models folder"}`}
                onclick={() => ws.downloadChosenModel()}
              >
                Download{chosenModel.sizeBytes === null ? "" : ` (${chosenModel.sizeEstimated ? "~" : ""}${formatSize(chosenModel.sizeBytes)})`}
              </button>
            {/if}
            <div class="flex min-w-64 grow">
              <PathInput {id} {invalid} {describedBy} placeholder={sample.model.path} title="Choose a Whisper model" filter={{ name: "Whisper models", extensions: ["bin"] }} bind:value={project.model.path} />
            </div>
          </div>
          <div class="mt-1.5 flex items-center gap-3 text-[0.8846rem] text-faint">
            {#if ws.modelsListed && ws.models.length === 0}
              <span class="text-warn">No models installed in engine/models, and none to download from {ws.settings.whisperDir || "the whisper.cpp folder"}. Set the whisper.cpp folder under Advanced settings.</span>
            {:else if ws.models.length > 0}
              <label class="flex items-center gap-1.5">
                <input type="checkbox" class="accent-accent" bind:checked={showAllModels} />
                Show all models
              </label>
            {/if}
          </div>
          {#if ws.download}
            {@const download = ws.download}
            <div class="mt-2 rounded border border-line bg-base p-2" aria-live="polite">
              <div class="flex items-center gap-2">
                <span class="flex-1">
                  {#if download.status === "running"}
                    Downloading {download.name}… {Math.round(download.fraction * 100)}%
                  {:else if download.status === "done"}
                    Downloaded {download.name}
                  {:else if download.status === "cancelled"}
                    Download of {download.name} cancelled
                  {:else}
                    <span class="text-bad">{download.error ?? `Couldn't download ${download.name}`}</span>
                  {/if}
                </span>
                {#if download.status === "running"}
                  <button class="btn" onclick={() => ws.cancelDownload()}>Cancel</button>
                {:else}
                  <button class="btn btn-icon" aria-label="Dismiss" onclick={() => ws.dismissDownload()}><Icon name="close" size={11} /></button>
                {/if}
              </div>
              {#if download.status === "running"}
                <div class="mt-1.5 h-1.5 overflow-hidden rounded-full bg-raised">
                  <div class="h-full rounded-full bg-accent transition-[width] duration-500 ease-out" style:width="{download.fraction * 100}%"></div>
                </div>
              {/if}
              {#if download.log.length > 0}
                <details class="mt-1.5" open={download.status === "failed"}>
                  <summary class="cursor-default text-[0.8846rem] text-faint">Log</summary>
                  <pre class="mt-1 max-h-32 overflow-auto whitespace-pre-wrap font-mono text-[0.8462rem] text-dim">{download.log.join("\n")}</pre>
                </details>
              {/if}
            </div>
          {/if}
        {/snippet}
      </Field>
    </section>

    <section class={SECTION}>
      <h2 class={HEADING}>Video</h2>
      <div class="grid grid-cols-2 gap-x-3">
        <Field label="Width" field="video.width">
          {#snippet children({ id, invalid, describedBy })}
            <input {id} type="number" min="2" step="2" class="input tabular" placeholder={String(sample.video.width)} bind:value={project.video.width} aria-invalid={invalid} aria-describedby={describedBy} />
          {/snippet}
        </Field>
        <Field label="Height" field="video.height">
          {#snippet children({ id, invalid, describedBy })}
            <input {id} type="number" min="2" step="2" class="input tabular" placeholder={String(sample.video.height)} bind:value={project.video.height} aria-invalid={invalid} aria-describedby={describedBy} />
          {/snippet}
        </Field>
      </div>
      <Field label="Background" field="video.background" hint="Behind the lyrics, below the cover">
        {#snippet children({ id, invalid, describedBy })}
          {@const standard = defaultProject().video.background}
          <div class="flex items-center gap-2">
            <input
              {id}
              type="color"
              class="h-8 w-11 cursor-default rounded border border-line-strong bg-transparent"
              aria-invalid={invalid}
              aria-describedby={describedBy}
              bind:value={() => pickerColor(project.video.background || standard), (color) => (project.video.background = color)}
            />
            <span class="tabular font-mono text-[0.9231rem] text-dim">
              {project.video.background.startsWith("#") ? project.video.background.toUpperCase() : project.video.background || standard}
            </span>
            {#if project.video.background !== standard}
              <button class="btn ml-auto" onclick={() => (project.video.background = standard)}>Reset</button>
            {/if}
          </div>
        {/snippet}
      </Field>
    </section>
  </div>

  <section class={SECTION}>
    <h2 class={HEADING}>Lyrics</h2>
    <FontPicker bind:font={project.layout} field="layout" label="Lyrics" />
    <div class="grid grid-cols-2 gap-x-3">
      <Field label="Font size" field="layout.fontSize">
        {#snippet children({ id, invalid, describedBy })}
          <input {id} type="number" min="1" class="input tabular" placeholder={String(sample.layout.fontSize)} bind:value={project.layout.fontSize} aria-invalid={invalid} aria-describedby={describedBy} />
        {/snippet}
      </Field>
      <Field label="Line height" field="layout.lineHeight">
        {#snippet children({ id, invalid, describedBy })}
          <input {id} type="number" min="1" class="input tabular" placeholder={String(sample.layout.lineHeight)} bind:value={project.layout.lineHeight} aria-invalid={invalid} aria-describedby={describedBy} />
        {/snippet}
      </Field>
    </div>
    <div class="grid grid-cols-[8.5rem_minmax(0,1fr)] items-center gap-x-3 py-1">
      <span id="lyrics-align-label" class="text-dim">Alignment</span>
      <div class="flex gap-1.5" role="group" aria-labelledby="lyrics-align-label">
        {#each [{ align: "left", label: "Left" }, { align: "center", label: "Center" }] as const as option (option.align)}
          <button
            class="btn"
            aria-pressed={(project.layout.align ?? "left") === option.align}
            onclick={() => {
              if (option.align === "left") {
                delete project.layout.align; // Left out for left, as in projects that never chose
              } else {
                project.layout.align = option.align;
              }
            }}
          >
            <Icon name="align-{option.align}" size={13} />
            {option.label}
          </button>
        {/each}
      </div>
    </div>
    <Field label="Text color" field="layout.textColor" hint="The lyrics; rhymes are highlighted behind them">
      {#snippet children(field)}
        {@render optionalColor(field, project.layout, "textColor", DEFAULT_TEXT_COLOR)}
      {/snippet}
    </Field>
  </section>

  <section class={SECTION}>
    <h2 class={HEADING}>Rhyme colors</h2>
    <div class="flex flex-wrap items-end gap-2 py-1">
      {#each project.colorSwatch as _, i (i)}
        <div class="flex flex-col items-center gap-1">
          <input
            type="color"
            aria-label="Rhyme color {i + 1}"
            class="h-8 w-11 cursor-default rounded border border-line-strong bg-transparent"
            bind:value={project.colorSwatch[i]}
          />
          <button class="text-faint hover:text-fg" aria-label="Remove rhyme color {i + 1}" onclick={() => project.colorSwatch.splice(i, 1)}>
            <Icon name="close" size={11} />
          </button>
        </div>
      {/each}
      <button class="btn btn-icon mb-5" aria-label="Add a rhyme color" onclick={() => project.colorSwatch.push(defaultProject().colorSwatch[project.colorSwatch.length % 6])}>
        <Icon name="plus" />
      </button>
    </div>
    <p class="text-[0.8846rem] text-faint">Each rhyme group takes the next color, starting over if there are more groups than colors.</p>
  </section>

  <details id="advanced-settings" class="{SECTION} min-[1500px]:col-span-2">
    <summary class="panel-title cursor-default select-none">Advanced settings</summary>
    <div class="mt-2">
      <Field label="Pronouncing dictionary" field="cmudict" hint="Saved with the project. Needed to detect rhymes.">
        {#snippet children({ id, invalid, describedBy })}
          <PathInput
            {id}
            {invalid}
            {describedBy}
            placeholder={sample.cmudict ?? undefined}
            title="Choose the pronouncing dictionary"
            filter={{ name: "Pronouncing dictionaries", extensions: ["dict"] }}
            bind:value={() => project.cmudict ?? "", (value) => (project.cmudict = value || null)}
          />
        {/snippet}
      </Field>
      <Field label="FFmpeg" field="settings.ffmpeg" hint="Belongs to this computer, not the project.">
        {#snippet children({ id, invalid, describedBy })}
          <PathInput {id} {invalid} {describedBy} title="Choose the FFmpeg program" bind:value={() => ws.settings.ffmpegPath, (value) => ws.setSetting("ffmpegPath", value)} />
        {/snippet}
      </Field>
      <Field label="whisper.cpp folder" field="settings.whisperDir" hint="Lists the models that can be downloaded, and downloads them into engine/models. Belongs to this computer, not the project.">
        {#snippet children({ id, invalid, describedBy })}
          <PathInput {id} {invalid} {describedBy} title="Choose the whisper.cpp folder" folder bind:value={() => ws.settings.whisperDir, (value) => ws.setSetting("whisperDir", value)} />
        {/snippet}
      </Field>
    </div>
  </details>
</div>

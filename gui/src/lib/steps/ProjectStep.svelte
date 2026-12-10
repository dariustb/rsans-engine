<script lang="ts">
  import Field from "#lib/components/Field.svelte";
  import Icon from "#lib/components/Icon.svelte";
  import PathInput from "#lib/components/PathInput.svelte";
  import { sampleProject } from "#lib/engine-simulated.ts";
  import { defaultProject, type ProjectFile } from "#lib/project.ts";
  import { ws } from "#lib/workspace.svelte.ts";

  // The Whisper models offered: one per size, English-only where there's a choice
  const MODELS = [
    ["tiny.en", "75 MiB"],
    ["base.en", "142 MiB"],
    ["small.en", "466 MiB"],
    ["medium.en", "1.5 GiB"],
    ["large-v3", "2.9 GiB"],
    ["large-v3-turbo", "1.5 GiB"],
  ];

  const project = $derived(ws.project as ProjectFile);

  // Shown in empty boxes as examples of what goes there
  const sample = sampleProject();

  function modelPath(name: string): string {
    return `models/ggml-${name}.bin`;
  }

  const IMAGE = { name: "Images", extensions: ["png", "jpg", "jpeg", "bmp", "gif", "tga"] };
  const FONT = { name: "Fonts", extensions: ["ttf", "otf", "ttc"] };
  const AUDIO = { name: "Audio", extensions: ["wav", "flac", "ogg", "opus", "mp3", "aiff", "aif"] };

  const SECTION = "rounded border border-line bg-panel p-3";
  const HEADING = "panel-title mb-1.5";
</script>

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
    <Field label="Cover image" field="header.media" hint="PNG, JPEG, BMP, GIF or TGA">
      {#snippet children({ id, invalid, describedBy })}
        <PathInput {id} {invalid} {describedBy} placeholder={sample.header.media} title="Choose a cover image" filter={IMAGE} bind:value={project.header.media} />
      {/snippet}
    </Field>
    <Field label="Header font" field="header.fontName" hint="The family name inside the font">
      {#snippet children({ id, invalid, describedBy })}
        <input {id} class="input" placeholder={sample.header.fontName} bind:value={project.header.fontName} aria-invalid={invalid} aria-describedby={describedBy} />
      {/snippet}
    </Field>
    <Field label="Header font file" field="header.fontPath">
      {#snippet children({ id, invalid, describedBy })}
        <PathInput {id} {invalid} {describedBy} placeholder={sample.header.fontPath} title="Choose the header font file" filter={FONT} bind:value={project.header.fontPath} />
      {/snippet}
    </Field>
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
  </section>

  <div class="grid content-start gap-3">
    <section class={SECTION}>
      <h2 class={HEADING}>Audio</h2>
      <Field
        label="Audio file"
        field="audio.path"
        hint={project.audio.length ? `${project.audio.length.toFixed(1)} seconds` : "WAV, FLAC, OGG, Opus, MP3 or AIFF"}
      >
        {#snippet children({ id, invalid, describedBy })}
          <PathInput {id} {invalid} {describedBy} placeholder={sample.audio.path} title="Choose the audio file" filter={AUDIO} bind:value={project.audio.path} />
        {/snippet}
      </Field>
    </section>

    <section class={SECTION}>
      <h2 class={HEADING}>Transcription</h2>
      <Field label="Whisper model" field="model.path" hint="Bigger models are more accurate but slower">
        {#snippet children({ id, invalid, describedBy })}
          <div class="flex gap-1.5">
            <select
              class="input w-44! shrink-0"
              aria-label="Choose a Whisper model"
              value={MODELS.find(([name]) => modelPath(name) === project.model.path)?.[0] ?? ""}
              onchange={(event) => {
                const name = event.currentTarget.value;
                if (name) {
                  project.model.path = modelPath(name);
                }
              }}
            >
              <option value="">Other file</option>
              {#each MODELS as [name, size] (name)}
                <option value={name}>{name} ({size})</option>
              {/each}
            </select>
            <PathInput {id} {invalid} {describedBy} placeholder={sample.model.path} title="Choose a Whisper model" filter={{ name: "Whisper models", extensions: ["bin"] }} bind:value={project.model.path} />
          </div>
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
      <Field label="Background" field="video.background" hint="An FFmpeg color name or hex value">
        {#snippet children({ id, invalid, describedBy })}
          <input {id} class="input" placeholder={sample.video.background} bind:value={project.video.background} aria-invalid={invalid} aria-describedby={describedBy} />
        {/snippet}
      </Field>
    </section>
  </div>

  <section class={SECTION}>
    <h2 class={HEADING}>Lyrics</h2>
    <Field label="Lyrics font" field="layout.fontName">
      {#snippet children({ id, invalid, describedBy })}
        <input {id} class="input" placeholder={sample.layout.fontName} bind:value={project.layout.fontName} aria-invalid={invalid} aria-describedby={describedBy} />
      {/snippet}
    </Field>
    <Field label="Lyrics font file" field="layout.fontPath">
      {#snippet children({ id, invalid, describedBy })}
        <PathInput {id} {invalid} {describedBy} placeholder={sample.layout.fontPath} title="Choose the lyrics font file" filter={FONT} bind:value={project.layout.fontPath} />
      {/snippet}
    </Field>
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
    <p class="text-[11.5px] text-faint">Each rhyme group takes the next color, starting over if there are more groups than colors.</p>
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
          <PathInput {id} {invalid} {describedBy} title="Choose the FFmpeg program" bind:value={ws.settings.ffmpegPath} />
        {/snippet}
      </Field>
      <Field label="whisper.cpp folder" field="settings.whisperDir" hint="Where models are stored. Belongs to this computer, not the project.">
        {#snippet children({ id, invalid, describedBy })}
          <PathInput {id} {invalid} {describedBy} title="Choose the whisper.cpp folder" folder bind:value={ws.settings.whisperDir} />
        {/snippet}
      </Field>
    </div>
  </details>
</div>

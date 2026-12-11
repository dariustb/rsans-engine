<script lang="ts">
  import { ws, type StepId } from "#lib/workspace.svelte.ts";
  import type { ValidationError } from "#lib/project.ts";
  import Icon from "./Icon.svelte";

  let { title, errors }: { title: string; errors: ValidationError[] } = $props();

  const NAMES: Record<string, string> = {
    "header.title": "Title",
    "header.titleSize": "Title size",
    "header.artist": "Artist",
    "header.artistSize": "Artist size",
    "header.fontName": "Header font",
    "header.fontPath": "Header font file",
    "header.media": "Cover image",
    "audio.path": "Audio file",
    "video.width": "Width",
    "video.height": "Height",
    "video.background": "Background",
    "layout.fontName": "Lyrics font",
    "layout.fontPath": "Lyrics font file",
    "layout.fontSize": "Font size",
    "layout.lineHeight": "Line height",
    "model.path": "Whisper model",
    cmudict: "Pronouncing dictionary",
    tokens: "Words",
  };

  function name(field: string): string {
    if (field.startsWith("tokens[")) {
      return "A word";
    }
    if (field.startsWith("colorSwatch")) {
      return "Colors";
    }
    return NAMES[field] ?? field;
  }

  // Takes you to the setting with the problem
  function reveal(field: string) {
    const step: StepId = field.startsWith("tokens") ? (field === "tokens" ? "transcribe" : "lyrics") : "project";
    ws.goToStep(step);
    if (field === "cmudict") {
      document.querySelector<HTMLDetailsElement>("#advanced-settings")?.setAttribute("open", "");
    }
    setTimeout(() => {
      // A font's file has no box of its own: it's chosen with the font
      const target = document.getElementById(`field-${field.replace(".fontPath", ".fontName")}`);
      target?.scrollIntoView({ block: "center" });
      target?.focus();
    });
  }
</script>

<div>
  <div class="flex items-center justify-between">
    <h3 class="font-semibold">{title}</h3>
    {#if errors.length === 0}
      <span class="flex items-center gap-1 text-ok"><Icon name="check" size={12} /> Ready</span>
    {:else}
      <span class="tabular text-bad">{errors.length} to fix</span>
    {/if}
  </div>
  {#if errors.length > 0}
    <ul class="mt-1">
      {#each errors as error (error.field + error.message)}
        <li>
          <button class="-mx-1 w-[calc(100%+0.5rem)] rounded px-1 py-0.5 text-left text-dim hover:bg-hover hover:text-fg" onclick={() => reveal(error.field)}>
            <span class="text-fg">{name(error.field)}</span>
            {error.message}
          </button>
        </li>
      {/each}
    </ul>
  {/if}
</div>

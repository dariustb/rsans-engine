<script lang="ts">
  import { isTauri } from "@tauri-apps/api/core";
  import { fonts, type FontFace } from "#lib/fonts.svelte.ts";
  import Field from "./Field.svelte";

  let {
    font = $bindable(),
    field,
    label,
  }: {
    font: { fontName: string; fontPath: string };
    field: "header" | "layout"; // The engine's name for this font's settings
    label: string;
  } = $props();

  const current = $derived(fonts.find(font.fontPath, font.fontName));
  const styles = $derived(current ? fonts.stylesWith(current) : []);
  const installed = $derived(current ? fonts.families.some((family) => family.family === current.family) : false);
  const shownFamily = $derived(current?.family ?? font.fontName);

  // A project's font may not be installed here: read its file to find out its styles
  $effect(() => {
    if (isTauri() && font.fontPath && !current) {
      fonts.inspect(font.fontPath).catch(() => {});
    }
  });

  function useFace(face: FontFace) {
    font.fontPath = face.path;
    font.fontName = face.name;
  }

  function chooseFamily(family: string) {
    const faces = fonts.families.find((option) => option.family === family)?.faces;
    if (faces) {
      useFace(faces[0]);
    }
  }
</script>

<Field label="{label} font" field="{field}.fontName">
  {#snippet children({ id, invalid, describedBy })}
    <!-- The font and its style share the row 2:1; the font has it all when there's no style to choose -->
    <div class="flex items-center gap-1.5">
      <select
        {id}
        class="input w-auto! min-w-0 flex-[2_1_0%]"
        value={shownFamily}
        disabled={fonts.families.length === 0}
        aria-invalid={invalid}
        aria-describedby={describedBy}
        onchange={(event) => chooseFamily(event.currentTarget.value)}
      >
        {#if !shownFamily}
          <option value="">{fonts.families.length === 0 ? "Fonts are listed in the desktop app" : "Choose a font"}</option>
        {:else if !installed}
          <option value={shownFamily}>{shownFamily} (not installed)</option>
        {/if}
        {#each fonts.families as option (option.family)}
          <option value={option.family}>{option.family}</option>
        {/each}
      </select>
      {#if styles.length > 1}
        <select
          class="input w-auto! min-w-0 flex-[1_1_0%]"
          aria-label="{label} font style"
          value={current?.name}
          onchange={(event) => {
            const face = styles.find((option) => option.name === event.currentTarget.value);
            if (face) {
              useFace(face);
            }
          }}
        >
          {#each styles as option (option.name)}
            <option value={option.name}>{option.style}</option>
          {/each}
        </select>
      {/if}
    </div>
  {/snippet}
</Field>

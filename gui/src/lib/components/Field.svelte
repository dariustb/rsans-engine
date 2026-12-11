<script lang="ts">
  import { REQUIRED } from "#lib/project.ts";
  import { ws } from "#lib/workspace.svelte.ts";
  import type { Snippet } from "svelte";

  let {
    label,
    field,
    hint,
    children,
  }: {
    label: string;
    field: string; // The engine's name for this setting, which errors refer to
    hint?: string;
    children: Snippet<[{ id: string; invalid: boolean; describedBy: string | undefined }]>;
  } = $props();

  const id = $derived(`field-${field}`);
  const errors = $derived(ws.errorsFor(field));
  // An empty box is flagged by its border and in the checks list, so only other problems are spelled out here
  const messages = $derived(errors.filter((message) => message !== REQUIRED));
  const describedBy = $derived(messages.length > 0 ? `${id}-error` : undefined);
</script>

<div class="grid grid-cols-[8.5rem_minmax(0,1fr)] items-start gap-x-3 py-1">
  <label for={id} class="pt-[0.5385rem] text-dim">{label}</label>
  <div>
    {@render children({ id, invalid: errors.length > 0, describedBy })}
    {#if messages.length > 0}
      <p id="{id}-error" class="mt-1 text-[0.8846rem] text-bad">{messages.join("; ")}</p>
    {:else if hint}
      <p class="mt-1 text-[0.8846rem] text-faint">{hint}</p>
    {/if}
  </div>
</div>

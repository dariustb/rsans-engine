<script lang="ts">
  import type { Snippet } from "svelte";

  let {
    title,
    onclose,
    wide = false,
    children,
    actions,
  }: { title: string; onclose: () => void; wide?: boolean; children: Snippet; actions?: Snippet } = $props();

  let element: HTMLDialogElement;

  // A real modal: traps focus, closes on Esc, restores focus afterwards
  $effect(() => {
    element.showModal();
    return () => element.close();
  });
</script>

<dialog
  bind:this={element}
  {onclose}
  class="m-auto max-h-[85vh] w-[calc(100vw-2rem)] overflow-hidden rounded-md border border-line-strong bg-panel text-fg shadow-2xl {wide
    ? 'max-w-2xl'
    : 'max-w-md'}"
>
  <div class="flex max-h-[85vh] flex-col">
    <h2 class="border-b border-line px-4 py-3 text-sm font-semibold">{title}</h2>
    <div class="min-h-0 overflow-y-auto px-4 py-3">
      {@render children()}
    </div>
    <div class="flex justify-end gap-2 border-t border-line px-4 py-3">
      {#if actions}
        {@render actions()}
      {:else}
        <!-- Focused first, rather than whatever comes first in the dialog -->
        <!-- svelte-ignore a11y_autofocus -->
        <button class="btn" autofocus onclick={onclose}>Close</button>
      {/if}
    </div>
  </div>
</dialog>

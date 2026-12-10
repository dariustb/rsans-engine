<script lang="ts">
  import { isTauri } from "@tauri-apps/api/core";
  import { isAbsolute } from "@tauri-apps/api/path";
  import { open, type DialogFilter } from "@tauri-apps/plugin-dialog";
  import { ws } from "#lib/workspace.svelte.ts";

  let {
    value = $bindable(),
    id,
    invalid,
    describedBy,
    placeholder,
    title,
    filter,
    folder = false,
  }: {
    value: string;
    id: string;
    invalid: boolean;
    describedBy?: string;
    placeholder?: string;
    title: string; // Names what the dialog is asking for
    filter?: DialogFilter;
    folder?: boolean;
  } = $props();

  async function browse() {
    if (!isTauri()) {
      ws.notify("File dialogs only work in the desktop app. Type a path for now.");
      return;
    }
    try {
      const chosen = await open({
        title,
        directory: folder,
        defaultPath: value && (await isAbsolute(value)) ? value : undefined,
        filters: filter ? [filter, { name: "All files", extensions: ["*"] }] : undefined,
      });
      if (chosen !== null) {
        value = chosen;
      }
    } catch (error) {
      ws.notify(`Couldn't open the file dialog: ${error}`);
    }
  }
</script>

<div class="flex min-w-0 grow gap-1.5">
  <input {id} class="input font-mono text-[0.9231rem]" bind:value {placeholder} spellcheck="false" aria-invalid={invalid} aria-describedby={describedBy} />
  <button class="btn" onclick={browse}>Browse…</button>
</div>

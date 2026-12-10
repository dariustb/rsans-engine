<script lang="ts">
  import { ws } from "#lib/workspace.svelte.ts";

  const actions = [
    { label: "New project", shortcut: "Ctrl+N", run: () => ws.newProject() },
    { label: "Open project…", shortcut: "Ctrl+O", run: () => ws.openProject() },
    { label: "Open sample project", shortcut: "", run: () => ws.openSampleProject() },
  ];
  const help = [
    { label: "Keyboard shortcuts", run: () => (ws.dialog = "shortcuts") },
    { label: "About RSANS", run: () => (ws.dialog = "about") },
  ];
</script>

<div class="flex h-full items-center justify-center p-6">
  <div class="w-full max-w-sm select-none">
    <h1 class="panel-title mb-2 px-2">Start</h1>
    <div class="flex flex-col">
      {#each actions as action (action.label)}
        <button class="flex h-8 items-center justify-between rounded px-2 text-left text-[1.0385rem] hover:bg-raised" onclick={action.run}>
          <span>{action.label}</span>
          <span class="text-[0.8462rem] text-faint">{action.shortcut}</span>
        </button>
      {/each}
    </div>
    <h2 class="panel-title mb-2 mt-6 px-2">Help</h2>
    <div class="flex flex-col">
      {#each help as action (action.label)}
        <button class="flex h-8 items-center rounded px-2 text-left text-[1.0385rem] hover:bg-raised" onclick={action.run}>
          {action.label}
        </button>
      {/each}
    </div>
  </div>
</div>

<script lang="ts">
  import { ws } from "#lib/workspace.svelte.ts";
  import { invoke, isTauri } from "@tauri-apps/api/core";
  import Dialog from "./Dialog.svelte";

  // What RSANS is built on, with each one's license
  const CREDITS = [
    ["FFmpeg", "LGPL/GPL"],
    ["whisper.cpp", "MIT"],
    ["CMU Pronouncing Dictionary", "FreeBSD"],
    ["Tauri", "MIT/Apache-2.0"],
    ["Svelte and SvelteKit", "MIT"],
    ["Tailwind CSS", "MIT"],
    ["FTXUI", "MIT"],
    ["CLI11", "New BSD"],
    ["nlohmann/json", "MIT"],
    ["fontconfig", "MIT"],
    ["libsndfile", "LGPL-2.1"],
    ["miniaudio", "Public domain/MIT-0"],
    ["libass", "ISC"],
    ["dr_libs", "MIT"],
    ["stb", "MIT"],
  ];

  const version = isTauri() ? invoke<string>("app_version") : Promise.resolve("");
</script>

<Dialog title="About RSANS" onclose={() => (ws.dialog = null)}>
  <div class="flex flex-col items-center py-3 text-center">
    <p class="text-[2rem] font-bold leading-none tracking-[0.12em]">RSANS</p>
    {#await version then value}
      {#if value}<p class="tabular mt-2 text-dim">Version {value}</p>{/if}
    {/await}
    <p class="mt-4">Lyric annotation editor and visualizer.</p>
    <p class="mt-4 text-faint">© 2026 Darius Brown</p>
    <p class="mt-0.5 select-text font-mono text-[0.8462rem] text-faint">github.com/dariustb/rsans-engine</p>
  </div>

  <details class="mt-2 border-t border-line pt-2">
    <summary class="cursor-default select-none text-dim">Acknowledgements</summary>
    <ul class="mt-2">
      {#each CREDITS as [name, license] (name)}
        <li class="flex justify-between gap-3 py-0.5">
          <span>{name}</span>
          <span class="text-faint">{license}</span>
        </li>
      {/each}
    </ul>
  </details>
</Dialog>

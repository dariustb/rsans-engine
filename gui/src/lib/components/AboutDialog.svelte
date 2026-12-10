<script lang="ts">
  import { ws } from "#lib/workspace.svelte.ts";
  import { invoke, isTauri } from "@tauri-apps/api/core";
  import Dialog from "./Dialog.svelte";

  const CREDITS = [
    ["FFmpeg", "Audio conversion and video rendering", "LGPL/GPL"],
    ["Whisper.cpp", "Speech recognition and word timing", "MIT"],
    ["CMU Pronouncing Dictionary", "Pronunciations for rhyme detection", "FreeBSD"],
    ["Tauri", "This desktop app", "MIT/Apache-2.0"],
    ["Svelte and SvelteKit", "This app's interface", "MIT"],
    ["Tailwind CSS", "This app's styling", "MIT"],
    ["FTXUI", "The terminal interface", "MIT"],
    ["CLI11", "Command line parsing", "New BSD"],
    ["nlohmann/json", "JSON serializing", "MIT"],
    ["fontconfig", "Finding installed fonts", "MIT"],
    ["libsndfile", "Reading audio files", "LGPL-2.1"],
    ["miniaudio", "Playing the song", "Public domain/MIT-0"],
    ["libass", "Subtitle rendering", "ISC"],
    ["dr_libs", "Audio decoding", "MIT"],
    ["stb", "Image reading", "MIT"],
  ];

  const version = isTauri() ? invoke<string>("app_version") : Promise.resolve("");
</script>

<Dialog title="About RSANS" wide onclose={() => (ws.dialog = null)}>
  <p>
    Turns a song into a time-synchronized lyric video, offline.
    {#await version then value}
      {#if value}<span class="tabular text-dim">Version {value}.</span>{/if}
    {/await}
  </p>
  <h3 class="panel-title mb-1 mt-4">Built with</h3>
  <table class="w-full">
    <tbody>
      {#each CREDITS as [name, use, license] (name)}
        <tr class="border-t border-line">
          <td class="py-1 pr-3 font-medium">{name}</td>
          <td class="py-1 pr-3 text-dim">{use}</td>
          <td class="whitespace-nowrap py-1 text-faint">{license}</td>
        </tr>
      {/each}
    </tbody>
  </table>
</Dialog>

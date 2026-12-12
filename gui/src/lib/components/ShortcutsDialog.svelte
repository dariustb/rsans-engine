<script lang="ts">
  import { ws } from "#lib/workspace.svelte.ts";
  import Dialog from "./Dialog.svelte";

  const GROUPS = [
    {
      title: "Anywhere",
      keys: [
        ["Ctrl+N", "New project"],
        ["Ctrl+O", "Open project"],
        ["Ctrl+S", "Save"],
        ["Ctrl+Shift+S", "Save as"],
        ["Ctrl+Z", "Undo an edit to the words"],
        ["Ctrl+Shift+Z or Ctrl+Y", "Redo it"],
        ["Ctrl+1 to Ctrl+5", "Go to a step"],
        ["Ctrl+Q", "Quit"],
        ["Space", "Play or pause, outside a text field"],
      ],
    },
    {
      title: "Timeline",
      keys: [
        ["Ctrl+scroll", "Zoom around the pointer"],
        ["Ctrl+= / Ctrl+-", "Zoom in / out"],
        ["Ctrl+0", "Show the whole song"],
        ["Scroll", "Move along the timeline"],
      ],
    },
    {
      title: "On a word (Lyrics and Rhymes)",
      keys: [
        ["Arrow keys", "Move between words"],
        ["S", "Set the word's start at the playhead, pinning it"],
        ["[ / ]", "Nudge the start 50 ms earlier / later"],
        ["Shift+[ / Shift+]", "Nudge the end 50 ms earlier / later"],
        ["Alt with [ or ]", "Nudge by 10 ms instead"],
        ["Alt+Up / Alt+Down", "Move the word to the line above / below"],
        ["Alt+Shift+Up / Down", "Put the word on a new line above / below"],
        ["Enter", "Edit the word"],
        ["A / B", "Add a word after / before"],
        ["Delete", "Delete the word"],
        ["Space", "Play from the word, or pause where it's got to"],
      ],
    },
  ];
</script>

<Dialog title="Keyboard shortcuts" onclose={() => (ws.dialog = null)}>
  {#each GROUPS as group, i (group.title)}
    <h3 class="panel-title mb-1 {i > 0 ? 'mt-4' : ''}">{group.title}</h3>
    <dl>
      {#each group.keys as [key, action] (key)}
        <div class="flex justify-between gap-4 border-t border-line py-1">
          <dt class="tabular font-medium">{key}</dt>
          <dd class="text-right text-dim">{action}</dd>
        </div>
      {/each}
    </dl>
  {/each}
</Dialog>

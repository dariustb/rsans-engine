<script lang="ts">
  import { onMount, tick } from "svelte";
  import AboutDialog from "#lib/components/AboutDialog.svelte";
  import Dialog from "#lib/components/Dialog.svelte";
  import MenuBar from "#lib/components/MenuBar.svelte";
  import ShortcutsDialog from "#lib/components/ShortcutsDialog.svelte";
  import StatusBar from "#lib/components/StatusBar.svelte";
  import StepBar from "#lib/components/StepBar.svelte";
  import Transport from "#lib/components/Transport.svelte";
  import VideoPreview from "#lib/components/VideoPreview.svelte";
  import Welcome from "#lib/components/Welcome.svelte";
  import { fonts } from "#lib/fonts.svelte.ts";
  import ExportStep from "#lib/steps/ExportStep.svelte";
  import Inspector from "#lib/steps/Inspector.svelte";
  import LyricsStep from "#lib/steps/LyricsStep.svelte";
  import ProjectStep from "#lib/steps/ProjectStep.svelte";
  import RhymesStep from "#lib/steps/RhymesStep.svelte";
  import TranscribeStep from "#lib/steps/TranscribeStep.svelte";
  import { revealWhenReady } from "#lib/startup.ts";
  import { STEPS, ws } from "#lib/workspace.svelte.ts";

  onMount(() => {
    const fontsListed = fonts.load().catch((error) => ws.notify(`Couldn't list the installed fonts: ${error}`));
    void ws.watchWindowClose();
    void revealWhenReady([fontsListed, ws.loadSettings()]);
  });

  let wordInput = $state<HTMLInputElement>();
  let main = $state<HTMLElement>();

  // Enter or adding a word on the sheet: edit it in the inspector. Focus moves
  // before the next keypress can arrive, or it would land on the sheet's shortcuts.
  async function editWord() {
    wordInput?.focus();
    await tick();
    wordInput?.select();
  }

  // Each step and each project starts from the top
  $effect(() => {
    void ws.step;
    void ws.project;
    if (main) {
      main.scrollTop = 0;
    }
  });

  function onKeydown(event: KeyboardEvent) {
    const target = event.target as HTMLElement;
    const inField = target.matches("input, select, textarea");

    if (event.ctrlKey || event.metaKey) {
      const key = event.key.toLowerCase();
      // Undo and redo the words' edits; a text box keeps its own
      if ((key === "z" || key === "y") && !event.altKey && !inField) {
        event.preventDefault();
        if (key === "y" || event.shiftKey) {
          ws.redo();
        } else {
          ws.undo();
        }
        return;
      }
      const actions: Record<string, () => void> = {
        n: () => ws.newProject(),
        o: () => ws.openProject(),
        s: () => void (event.shiftKey ? ws.saveAs() : ws.save()),
        q: () => ws.quit(),
      };
      if (actions[key]) {
        event.preventDefault();
        actions[key]();
      } else if (/^[1-5]$/.test(key)) {
        event.preventDefault();
        ws.goToStep(STEPS[Number(key) - 1].id);
      }
      return;
    }

    // S sets the selected word's start at the playhead, wherever the focus is on
    // the word steps, so the timeline can be clicked to seek first
    if (
      event.key.toLowerCase() === "s" &&
      !event.altKey &&
      !event.shiftKey &&
      !inField &&
      ws.project &&
      (ws.step === "lyrics" || ws.step === "rhymes") &&
      ws.tokens.length > 0
    ) {
      event.preventDefault();
      ws.setWordStartAtPlayhead();
      return;
    }

    // Space plays and pauses, unless it's doing its usual job here
    if (event.key === " " && !inField && !target.matches("button, summary, a")) {
      event.preventDefault();
      ws.togglePlayback();
    }
  }
</script>

<svelte:window onkeydown={onKeydown} />

<div class="flex h-screen flex-col overflow-hidden">
  <MenuBar />
  <StepBar />

  <div class="flex min-h-0 flex-1">
    <main bind:this={main} class="min-w-0 flex-1 overflow-y-auto bg-grain">
      {#if !ws.project}
        <Welcome />
      {:else if ws.step === "project"}
        <ProjectStep />
      {:else if ws.step === "transcribe"}
        <TranscribeStep />
      {:else if ws.step === "lyrics"}
        <LyricsStep onedit={editWord} />
      {:else if ws.step === "rhymes"}
        <RhymesStep onedit={editWord} />
      {:else}
        <ExportStep />
      {/if}
    </main>

    <!-- Grows with the window: 20% of it, from today's 16rem up to 24rem -->
    <div class="w-[clamp(16rem,20vw,24rem)] shrink-0">
      <Inspector bind:textInput={wordInput} />
    </div>

    {#if ws.showPreview}
      <div class="hidden w-[min(30rem,34vw)] shrink-0 min-[1100px]:block">
        <VideoPreview />
      </div>
    {/if}
  </div>

  <Transport />
  <StatusBar />
</div>

{#if ws.dialog === "about"}
  <AboutDialog />
{:else if ws.dialog === "shortcuts"}
  <ShortcutsDialog />
{/if}

{#if ws.confirm}
  <Dialog title={ws.confirm.title} onclose={() => ws.cancelConfirm()}>
    <p>{ws.confirm.body}</p>
    {#snippet actions()}
      {#if ws.confirm?.alternative}
        <button class="btn mr-auto" onclick={() => ws.chooseAlternative()}>{ws.confirm.alternative.label}</button>
      {/if}
      <button class="btn" onclick={() => ws.cancelConfirm()}>Cancel</button>
      <button class="btn btn-primary" onclick={() => ws.acceptConfirm()}>{ws.confirm?.confirmLabel}</button>
    {/snippet}
  </Dialog>
{/if}

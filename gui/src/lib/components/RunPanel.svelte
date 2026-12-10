<script lang="ts">
  import { ws } from "#lib/workspace.svelte.ts";
  import type { EngineStep } from "#lib/project.ts";
  import Icon from "./Icon.svelte";

  const STAGES: Record<EngineStep, { id: string; label: string }[]> = {
    analyze: [
      { id: "converting-audio", label: "Convert audio" },
      { id: "loading-model", label: "Load Whisper model" },
      { id: "transcribing", label: "Transcribe vocals" },
    ],
    rhyme: [{ id: "detecting-rhymes", label: "Detect rhymes" }],
    export: [
      { id: "building-subtitles", label: "Build subtitles" },
      { id: "rendering", label: "Render video" },
    ],
  };

  const STEP_LABELS: Record<EngineStep, string> = { analyze: "Transcribe", rhyme: "Rhymes", export: "Export" };

  let { kinds }: { kinds: string[] } = $props();

  let logOpen = $state(false);

  const run = $derived(ws.run && kinds.includes(ws.run.kind) ? ws.run : null);
  const active = $derived(run?.status === "running" || run?.status === "paused");

  function stageState(stageId: string): "waiting" | "active" | "done" {
    if (!run) {
      return "waiting";
    }
    const steps = run.plan;
    const stepIndex = steps.indexOf(run.step);
    const owner = steps.findIndex((s) => STAGES[s].some((stage) => stage.id === stageId));
    if (owner < stepIndex || (owner === stepIndex && run.status === "done")) {
      return "done";
    }
    if (owner > stepIndex) {
      return "waiting";
    }
    if (run.stage === stageId) {
      return "active";
    }
    return run.stagesSeen.includes(stageId) ? "done" : "waiting";
  }
</script>

{#if run}
  <section class="rounded border border-line bg-panel" aria-label="{run.label} progress">
    <div class="flex items-center justify-between gap-3 border-b border-line px-3 py-2">
      <div class="font-semibold">
        {run.label}
        <span class="ml-1 font-normal text-dim">
          {#if run.status === "running"}running{/if}
          {#if run.status === "paused"}paused{/if}
          {#if run.status === "done"}finished{/if}
          {#if run.status === "cancelled"}cancelled{/if}
          {#if run.status === "failed"}failed{/if}
        </span>
      </div>
      {#if active}
        <div class="flex gap-1.5">
          {#if run.status === "paused"}
            <button class="btn" onclick={() => ws.resumeRun()}><Icon name="play" size={12} /> Resume</button>
          {:else}
            <button class="btn" onclick={() => ws.pauseRun()}><Icon name="pause" size={12} /> Pause</button>
          {/if}
          <button class="btn" onclick={() => ws.cancelRun()}>Cancel</button>
        </div>
      {/if}
    </div>

    <ol class="px-3 py-2">
      {#each run.plan as step (step)}
        {#if run.plan.length > 1}
          <li class="panel-title mt-2 first:mt-0">{STEP_LABELS[step]}</li>
        {/if}
        {#each STAGES[step] as stage (stage.id)}
          {@const state = stageState(stage.id)}
          <li class="flex h-7 items-center gap-2 {state === 'waiting' ? 'text-faint' : ''}">
            <span class="flex w-4 justify-center">
              {#if state === "done"}
                <span class="text-ok"><Icon name="check" size={13} /></span>
              {:else if state === "active" && run.status === "running"}
                <span class="size-2 animate-pulse rounded-full bg-accent"></span>
              {:else if state === "active"}
                <span class="size-2 rounded-full bg-accent"></span>
              {:else}
                <span class="size-1.5 rounded-full bg-line-strong"></span>
              {/if}
            </span>
            <span class="w-40">{stage.label}</span>
            {#if state === "active" && run.fraction > 0 && run.status !== "failed"}
              <span class="tabular text-dim">{Math.round(run.fraction * 100)}%</span>
            {/if}
          </li>
        {/each}
      {/each}
    </ol>

    {#if active}
      <div class="px-3 pb-3">
        <div class="h-1.5 overflow-hidden rounded-full bg-raised">
          <div class="h-full rounded-full bg-accent transition-[width] duration-500 ease-out" style:width="{run.fraction * 100}%"></div>
        </div>
      </div>
    {/if}

    {#if run.error}
      <p class="border-t border-line px-3 py-2 text-bad" role="alert">{run.error}</p>
    {/if}

    <div class="border-t border-line">
      <button class="flex h-8 w-full items-center gap-1.5 px-3 text-left text-dim hover:text-fg" aria-expanded={logOpen} onclick={() => (logOpen = !logOpen)}>
        <span class="transition-transform {logOpen ? 'rotate-90' : ''}"><Icon name="chevron" size={11} /></span>
        Log
        <span class="tabular text-faint">{run.log.length}</span>
      </button>
      {#if logOpen}
        <pre class="max-h-44 overflow-auto border-t border-line bg-base px-3 py-2 font-mono text-[0.8846rem] leading-relaxed text-dim">{run.log.join("\n") || "Nothing logged yet"}</pre>
      {/if}
    </div>
  </section>
{/if}

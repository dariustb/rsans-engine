<script lang="ts">
  import { STEPS, ws, type StepState } from "#lib/workspace.svelte.ts";
  import Icon from "./Icon.svelte";

  const STATE_TEXT: Record<StepState, string> = {
    todo: "",
    done: "Done",
    attention: "Needs attention",
    running: "Running",
  };

  const currentIndex = $derived(STEPS.findIndex((s) => s.id === ws.step));
  const next = $derived(STEPS[currentIndex + 1]);
</script>

<div class="flex h-11 shrink-0 select-none items-center justify-between gap-3 border-b border-line bg-panel px-2">
  <nav aria-label="Steps" class="flex min-w-0 items-center overflow-x-auto">
    {#each STEPS as step, index (step.id)}
      {@const state = ws.stepState(step.id)}
      {@const current = ws.project !== null && ws.step === step.id}
      {#if index > 0}
        <span class="mx-1 text-line-strong"><Icon name="chevron" size={12} /></span>
      {/if}
      <button
        disabled={!ws.project}
        aria-current={current ? "step" : undefined}
        class="flex h-8 items-center gap-2 rounded px-3 enabled:hover:bg-hover disabled:text-faint/70 {current ? 'bg-raised font-semibold' : ''}"
        onclick={() => ws.goToStep(step.id)}
      >
        <span
          class="flex size-[1.3846rem] items-center justify-center rounded-full border text-[0.7692rem] font-semibold tabular
            {state === 'done' ? 'border-ok/70 text-ok' : ''}
            {state === 'attention' ? 'border-warn text-warn' : ''}
            {state === 'running' ? 'border-accent text-accent animate-pulse' : ''}
            {state === 'todo' ? 'border-line-strong' : ''}
            {current && state === 'todo' ? 'border-accent text-accent' : ''}"
        >
          {#if state === "done"}
            <Icon name="check" size={11} />
          {:else if state === "attention"}
            <Icon name="alert" size={11} />
          {:else}
            {index + 1}
          {/if}
        </span>
        <!-- The hidden bold copy holds the width, so selecting a step doesn't move the others -->
        <span class="inline-grid">
          <span class="[grid-area:1/1]">{step.label}</span>
          <span aria-hidden="true" class="invisible [grid-area:1/1] font-semibold">{step.label}</span>
        </span>
        {#if STATE_TEXT[state]}<span class="sr-only">({STATE_TEXT[state]})</span>{/if}
      </button>
    {/each}
  </nav>

  {#if ws.project && next}
    <button class="btn shrink-0" onclick={() => ws.goToStep(next.id)}>
      Next: {next.label}
      <Icon name="arrow" size={13} />
    </button>
  {/if}
</div>

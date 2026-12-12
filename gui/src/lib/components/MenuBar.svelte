<script lang="ts">
  import { STEPS, ws } from "#lib/workspace.svelte.ts";

  interface Item {
    label?: string;
    shortcut?: string;
    action?: () => void;
    disabled?: boolean;
    checked?: boolean;
  }
  interface Menu {
    label: string;
    items: Item[];
  }

  const noProject = $derived(!ws.project);

  // A menu entry for a step, which takes you to where it runs
  function runItem(label: string, kind: "analyze" | "rhyme" | "export", step: "transcribe" | "rhymes" | "export"): Item {
    return {
      label,
      disabled: noProject || ws.running,
      action: () => {
        ws.goToStep(step);
        if (kind === "export") {
          ws.exportPath ||= ws.suggestedExportPath();
        }
        ws.start(kind);
      },
    };
  }

  function capitalized(text: string): string {
    return text.charAt(0).toUpperCase() + text.slice(1);
  }

  const menus: Menu[] = $derived([
    {
      label: "File",
      items: [
        { label: "New Project", shortcut: "Ctrl+N", action: () => ws.newProject() },
        { label: "Open Project…", shortcut: "Ctrl+O", action: () => ws.openProject() },
        { label: "Open Sample Project", action: () => ws.openSampleProject() },
        {},
        { label: "Save", shortcut: "Ctrl+S", disabled: noProject, action: () => void ws.save() },
        { label: "Save As…", shortcut: "Ctrl+Shift+S", disabled: noProject, action: () => ws.saveAs() },
        {},
        { label: "Close Project", disabled: noProject, action: () => ws.closeProject() },
        { label: "Quit", shortcut: "Ctrl+Q", action: () => ws.quit() },
      ],
    },
    {
      label: "Edit",
      items: [
        { label: ws.undoLabel ? `Undo ${capitalized(ws.undoLabel)}` : "Undo", shortcut: "Ctrl+Z", disabled: !ws.undoLabel, action: () => ws.undo() },
        { label: ws.redoLabel ? `Redo ${capitalized(ws.redoLabel)}` : "Redo", shortcut: "Ctrl+Shift+Z", disabled: !ws.redoLabel, action: () => ws.redo() },
      ],
    },
    {
      label: "Run",
      items: [
        runItem("Transcribe", "analyze", "transcribe"),
        runItem("Detect Rhymes", "rhyme", "rhymes"),
        runItem("Export Video", "export", "export"),
        {},
        { label: "Cancel Running Step", disabled: !ws.running, action: () => ws.cancelRun() },
      ],
    },
    {
      label: "View",
      items: [
        ...STEPS.map((step, i) => ({
          label: step.label,
          shortcut: `Ctrl+${i + 1}`,
          disabled: noProject,
          checked: !noProject && ws.step === step.id,
          action: () => ws.goToStep(step.id),
        })),
        {},
        { label: "Video Preview", checked: ws.showPreview, action: () => (ws.showPreview = !ws.showPreview) },
      ],
    },
    {
      label: "Help",
      items: [
        { label: "Keyboard Shortcuts", action: () => (ws.dialog = "shortcuts") },
        { label: "About RSANS", action: () => (ws.dialog = "about") },
      ],
    },
  ]);

  let openIndex = $state<number | null>(null);
  let bar: HTMLElement;

  function focusItem(position: "first" | "last" | "next" | "previous") {
    const items = [...(bar.querySelectorAll<HTMLButtonElement>('[role^="menuitem"]:not(:disabled)'))].filter((item) =>
      item.closest('[role="menu"]'),
    );
    if (items.length === 0) {
      return;
    }
    const current = items.indexOf(document.activeElement as HTMLButtonElement);
    const target =
      position === "first"
        ? 0
        : position === "last"
          ? items.length - 1
          : position === "next"
            ? (current + 1) % items.length
            : (current - 1 + items.length) % items.length;
    items[target].focus();
  }

  function openMenu(index: number, focusFirst = false) {
    openIndex = index;
    if (focusFirst) {
      queueMicrotask(() => setTimeout(() => focusItem("first")));
    }
  }

  function closeMenu(returnFocus = false) {
    const index = openIndex;
    openIndex = null;
    if (returnFocus && index !== null) {
      bar.querySelectorAll<HTMLButtonElement>("[data-menu-button]")[index]?.focus();
    }
  }

  function onKeydown(event: KeyboardEvent) {
    const count = menus.length;
    if (openIndex === null) {
      return;
    }
    switch (event.key) {
      case "Escape":
        closeMenu(true);
        break;
      case "ArrowDown":
        focusItem(bar.querySelector('[role="menu"] :focus') ? "next" : "first");
        break;
      case "ArrowUp":
        focusItem(bar.querySelector('[role="menu"] :focus') ? "previous" : "last");
        break;
      case "ArrowRight":
        openMenu((openIndex + 1) % count, true);
        break;
      case "ArrowLeft":
        openMenu((openIndex - 1 + count) % count, true);
        break;
      default:
        return;
    }
    event.preventDefault();
  }

  function choose(item: Item) {
    closeMenu();
    item.action?.();
  }
</script>

<svelte:window
  onpointerdown={(event) => {
    if (openIndex !== null && !bar.contains(event.target as Node)) {
      closeMenu();
    }
  }}
/>

<header class="flex h-7 shrink-0 select-none items-center justify-between border-b border-line bg-panel">
  <div bind:this={bar} class="relative flex h-full" role="menubar" tabindex="-1" aria-label="Main menu" onkeydown={onKeydown}>
    {#each menus as menu, index (menu.label)}
      <div class="relative h-full">
        <button
          data-menu-button
          role="menuitem"
          aria-haspopup="menu"
          aria-expanded={openIndex === index}
          class="h-full px-2.5 hover:bg-hover {openIndex === index ? 'bg-hover' : ''}"
          onclick={() => (openIndex === index ? closeMenu() : openMenu(index))}
          onpointerenter={() => {
            if (openIndex !== null) {
              openMenu(index);
            }
          }}
          onkeydown={(event) => {
            if (openIndex === null && (event.key === "ArrowDown" || event.key === "Enter" || event.key === " ")) {
              event.preventDefault();
              openMenu(index, true);
            }
          }}
        >
          {menu.label}
        </button>
        {#if openIndex === index}
          <div role="menu" aria-label={menu.label} class="absolute left-0 top-full z-50 min-w-56 rounded-b border border-line-strong bg-raised py-1 shadow-xl">
            {#each menu.items as item, itemIndex (itemIndex)}
              {#if item.label}
                <button
                  role={item.checked !== undefined ? "menuitemcheckbox" : "menuitem"}
                  aria-checked={item.checked}
                  disabled={item.disabled}
                  class="flex h-7 w-full items-center gap-2 px-2 text-left enabled:hover:bg-accent enabled:hover:text-on-accent enabled:focus:bg-accent enabled:focus:text-on-accent focus:outline-none disabled:text-faint/60"
                  onclick={() => choose(item)}
                >
                  <span class="w-3 text-center" aria-hidden="true">{item.checked ? "•" : ""}</span>
                  <span class="flex-1">{item.label}</span>
                  {#if item.shortcut}
                    <span class="pl-6 text-[0.8462rem] opacity-70">{item.shortcut}</span>
                  {/if}
                </button>
              {:else}
                <div class="my-1 border-t border-line-strong" role="separator"></div>
              {/if}
            {/each}
          </div>
        {/if}
      </div>
    {/each}
  </div>

  <div class="truncate px-3 text-[0.9231rem] text-dim">
    {#if ws.project}
      <span class="text-fg">{ws.displayName}</span>{#if ws.dirty}<span title="Unsaved changes" class="ml-1 text-accent">●<span class="sr-only">Unsaved changes</span></span>{/if}
    {/if}
  </div>
</header>

// The main window starts hidden behind a splash window (static/splash.html), so
// nothing half-loaded is seen. This shows it once the app is drawn with what it
// needs: the installed fonts, the settings and Whisper models, and its web fonts.

import { invoke, isTauri } from "@tauri-apps/api/core";
import { tick } from "svelte";

// Shown anyway after this long, so a slow font scan can't hold the app back.
// (The backend also shows it after 15 seconds if this never runs.)
const LONGEST_WAIT_MS = 8000;

export async function revealWhenReady(tasks: Promise<unknown>[]) {
  if (!isTauri()) {
    return;
  }
  const loaded = Promise.allSettled([...tasks, document.fonts.ready]);
  await Promise.race([loaded, new Promise((resolve) => setTimeout(resolve, LONGEST_WAIT_MS))]);
  // Lets Svelte put what was loaded on the page before it's shown
  await tick();
  await invoke("app_ready").catch(() => {});
}

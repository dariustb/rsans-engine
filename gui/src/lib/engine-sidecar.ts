// The real engine: the `rsans-engine` sidecar, run by the Rust backend (src-tauri/src/engine.rs).
// Each step hands it the project and gets back the one it produced, with the
// events `rsans-engine --json` prints passed along as they arrive.

import { Channel, invoke } from "@tauri-apps/api/core";
import type { Engine, EngineEvent, EngineRun } from "./engine";
import type { EngineStep, ProjectFile } from "./project";

type Control = "pause" | "resume" | "cancel";

export const sidecarEngine: Engine = {
  connected: true,

  run(step: EngineStep, project: ProjectFile, output: string | null, ffmpeg: string, onEvent: (e: EngineEvent) => void): EngineRun {
    const runId = crypto.randomUUID();
    const events = new Channel<EngineEvent>();
    events.onmessage = onEvent;

    const finished = invoke<ProjectFile | null>("engine_run", { runId, step, project, output, ffmpeg, onEvent: events }).catch(
      (error) => {
        onEvent({ event: "error", message: String(error), errors: [] });
        return null;
      },
    );

    const control = (action: Control) => {
      invoke("engine_control", { runId, action }).catch(() => {});
    };

    return {
      finished,
      pause: () => control("pause"),
      resume: () => control("resume"),
      cancel: () => control("cancel"),
    };
  },
};

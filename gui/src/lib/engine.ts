// How the app talks to the engine. The events are those `rsans --json` prints
// (see "Machine-readable output" in the readme), so connecting the real sidecar
// means replacing the engine exported at the bottom of this file.

import { simulatedEngine } from "./engine-simulated";
import type { EngineStep, ProjectFile, ValidationError } from "./project";

export type EngineEvent =
  | { event: "stage"; step: EngineStep; stage: string }
  | { event: "progress"; step: EngineStep; fraction: number }
  | { event: "log"; step: EngineStep; level: string; message: string }
  | { event: "done"; step: EngineStep; output?: string }
  | { event: "error"; message: string; errors: ValidationError[] }
  | { event: "cancelled" };

export interface EngineRun {
  // The project the step produced, or null if it failed or was cancelled
  // (an "error" or "cancelled" event says which)
  finished: Promise<ProjectFile | null>;
  pause(): void;
  resume(): void;
  cancel(): void;
}

export interface Engine {
  // False while runs are simulated, which the app tells the user
  connected: boolean;
  run(
    step: EngineStep,
    project: ProjectFile,
    output: string | null,
    onEvent: (event: EngineEvent) => void,
  ): EngineRun;
}

export const engine: Engine = simulatedEngine;

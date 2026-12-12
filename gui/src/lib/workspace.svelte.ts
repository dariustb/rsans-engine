// Everything the editor is showing: the open project, the current step, the
// selected word, the playhead and any running step.

import { Channel, invoke, isTauri } from "@tauri-apps/api/core";
import { untrack } from "svelte";
import { AudioPlayer } from "./audio-player";
import { standardFont, type FontFace } from "./fonts.svelte";
import { engine, type EngineEvent, type EngineRun } from "./engine";
import { sampleProject } from "./engine-simulated";
import {
  defaultProject,
  formatTime,
  validateForAnalyze,
  validateForExport,
  validateForRhyme,
  type EngineStep,
  type ProjectFile,
  type Token,
  type ValidationError,
} from "./project";

// The bundled dictionary if it's there, so new projects can detect rhymes without asking
async function findDefaultCmudict(): Promise<string | null> {
  return isTauri() ? invoke<string | null>("default_cmudict").catch(() => null) : null;
}

function useFont(project: ProjectFile, font: FontFace | null) {
  if (font) {
    project.header.fontName = project.layout.fontName = font.name;
    project.header.fontPath = project.layout.fontPath = font.path;
  }
}

export const STEPS = [
  { id: "project", label: "Project" },
  { id: "transcribe", label: "Transcribe" },
  { id: "lyrics", label: "Lyrics" },
  { id: "rhymes", label: "Rhymes" },
  { id: "export", label: "Export" },
] as const;

export type StepId = (typeof STEPS)[number]["id"];
export type StepState = "todo" | "done" | "attention" | "running";

export type RunKind = EngineStep;

const RUN_LABELS: Record<RunKind, string> = {
  analyze: "Transcribe",
  rhyme: "Detect rhymes",
  export: "Export",
};

export interface RunState {
  kind: RunKind;
  label: string;
  plan: EngineStep[];
  step: EngineStep;
  stage: string | null;
  stagesSeen: string[];
  fraction: number;
  log: string[];
  status: "running" | "paused" | "done" | "cancelled" | "failed";
  error: string | null;
}

export type DialogId = "about" | "shortcuts";

// A model whisper.cpp can download, or one already installed, from the backend
// (src-tauri/src/models.rs)
export interface WhisperModel {
  name: string;
  path: string; // engine/models/ggml-<name>.bin, as a full path
  installed: boolean;
  sizeBytes: number | null;
  sizeEstimated: boolean;
  main: boolean; // Offered without "Show all"
}

export function formatSize(bytes: number): string {
  const mib = 1024 * 1024;
  return bytes >= 1024 * mib ? `${(bytes / (1024 * mib)).toFixed(1)} GiB` : `${Math.round(bytes / mib)} MiB`;
}

// "base.en ✓", "medium.en (1.5 GiB)" or "large-v3-q5_0 (~1.1 GiB)", as the terminal UI labels them
export function modelLabel(model: WhisperModel): string {
  if (model.installed) {
    return `${model.name} ✓`;
  }
  if (model.sizeBytes === null) {
    return `${model.name} (size unknown)`;
  }
  return `${model.name} (${model.sizeEstimated ? "~" : ""}${formatSize(model.sizeBytes)})`;
}

export interface DownloadState {
  name: string;
  stage: string | null;
  fraction: number;
  log: string[];
  status: "running" | "done" | "failed" | "cancelled";
  error: string | null;
}

type DownloadEvent =
  | { event: "stage"; stage: string }
  | { event: "progress"; fraction: number }
  | { event: "log"; message: string }
  | { event: "done"; output: string }
  | { event: "error"; message: string }
  | { event: "cancelled" };

type SettingName = "ffmpegPath" | "whisperDir" | "cmudictPath";
const SETTING_SAVE_DELAY_MS = 500;

// Moving a word to another line. Lines are runs of words in time order, as the
// engine reads them, so the words between it and the line break go with it.
export type LineMove = "up" | "down" | "new-above" | "new-below";

// Re-times words between two fixed points: first (whose start stays) and its
// following words, from their old span [oldFrom, oldTo] to [newFrom, newTo].
// Times are scaled, so they keep their spacing. If the words weren't in order
// within the old span, as when they're badly out of sync, scaling would crush
// some of them, so they're spread evenly instead. first's start is set by the caller.
function fitBetween(first: Token, words: Token[], oldFrom: number, oldTo: number, newFrom: number, newTo: number) {
  const span = newTo - newFrom;
  const times = [oldFrom, ...words.flatMap((word) => [word.startMs, word.endMs]), oldTo];
  const inOrder = oldTo > oldFrom && times.every((ms, i) => i === 0 || ms >= times[i - 1]);
  if (inOrder) {
    const scale = span / (oldTo - oldFrom);
    const map = (ms: number) => Math.round(newFrom + (Math.min(Math.max(ms, oldFrom), oldTo) - oldFrom) * scale);
    first.endMs = Math.max(first.startMs, map(first.endMs));
    for (const word of words) {
      word.startMs = map(word.startMs);
      word.endMs = map(word.endMs);
    }
  } else {
    spreadEvenly([first, ...words], newFrom, newTo);
  }
}

// Gives each word an equal share of [from, to], one after another
function spreadEvenly(words: Token[], from: number, to: number) {
  const slot = (to - from) / words.length;
  words.forEach((word, i) => {
    word.startMs = Math.round(from + i * slot);
    word.endMs = Math.round(from + (i + 1) * slot);
  });
}

export interface ConfirmRequest {
  title: string;
  body: string;
  confirmLabel: string;
  action: () => void;
  // A second choice besides confirming and cancelling, e.g. "Don't save"
  alternative?: { label: string; action: () => void };
  cancel?: () => void;
}

// --- Project files, named as the terminal UI names them

const PROJECT_EXTENSION = ".rsans";

// The path with the project extension: ".json" is replaced, and any other
// extension is kept with ".rsans" added ("my.song" -> "my.song.rsans")
export function withProjectExtension(path: string): string {
  if (path.endsWith(PROJECT_EXTENSION)) {
    return path;
  }
  return path.endsWith(".json") ? path.slice(0, -".json".length) + PROJECT_EXTENSION : path + PROJECT_EXTENSION;
}

// A file name from free text: "My Song!" -> "my-song" ("" if nothing's left)
export function fileNameFrom(text: string): string {
  return text
    .toLowerCase()
    .replace(/[^a-z0-9]+/g, "-")
    .replace(/^-+|-+$/g, "");
}

function baseName(path: string): string {
  return path.slice(path.lastIndexOf("/") + 1);
}

export function folderOf(path: string): string | null {
  const slash = path.lastIndexOf("/");
  return path.startsWith("/") && slash >= 0 ? path.slice(0, slash) || "/" : null;
}

function errorText(error: unknown): string {
  return error instanceof Error ? error.message : String(error);
}

const UNDO_LIMIT = 200; // Edits kept to undo

// The words as they were before an edit, to go back to
interface WordsSnapshot {
  label: string; // What the edit was, e.g. "delete word"
  tokens: Token[];
  selectedWord: number;
  rhymesOutOfDate: boolean;
}

const NUDGE_LIMIT_MS = 1000; // Longest gap a new word fills
const MIN_WORD_MS = 10; // Shortest a nudge leaves the word next to it

class Workspace {
  project = $state<ProjectFile | null>(null);
  filePath = $state<string | null>(null); // Null until the project has been saved
  fileName = $state<string | null>(null); // What the project is called in the title bar
  private windowClosing = false;
  step = $state<StepId>("project");
  private savedSnapshot = $state("");

  selectedWord = $state(0);
  rhymesOutOfDate = $state(false);

  // Edits to the words that can be undone and redone, for the open project only
  private history = $state.raw<{ project: ProjectFile | null; undo: WordsSnapshot[]; redo: WordsSnapshot[] }>({
    project: null,
    undo: [],
    redo: [],
  });
  private lastEditKey: string | null = null; // Repeats of the same edit are one step

  playheadMs = $state(0);
  playback = $state<"stopped" | "playing" | "paused">("stopped");
  audioLoading = $state(false);
  private audioDurationMs = $state<number | null>(null);
  // The song itself in the app. In a plain browser there's no backend to read
  // the file, so a timer moves the playhead in silence instead.
  private player = isTauri() ? new AudioPlayer() : null;
  private playRequest = 0; // Counts plays, so a stopped one doesn't start once its audio loads
  private playbackFrame: number | null = null;
  private playbackTimer: ReturnType<typeof setInterval> | null = null;
  private playbackLastTick = 0;

  run = $state<RunState | null>(null);
  private engineRun: EngineRun | null = null;
  exportPath = $state("");
  exported = $state(false);
  exportedPath = $state(""); // The video the last export wrote, whatever the path is changed to since

  // Settings of this computer rather than the project
  // Settings of this computer, shared with the terminal UI through
  // ~/.config/rsans/settings.json. These are the values in use.
  settings = $state({ ffmpegPath: "ffmpeg", whisperDir: "" });
  private settingTimers = new Map<SettingName, ReturnType<typeof setTimeout>>();

  // The models installed in engine/models or offered by the whisper.cpp folder, and the one downloading
  models = $state<WhisperModel[]>([]);
  modelsListed = $state(false);
  download = $state<DownloadState | null>(null);
  private modelsRequest = 0;

  showPreview = $state(true);
  dialog = $state<DialogId | null>(null);
  confirm = $state<ConfirmRequest | null>(null);
  notice = $state("");
  private noticeTimer: ReturnType<typeof setTimeout> | null = null;

  readonly engineConnected = engine.connected;

  // --- What's derived from the project

  dirty = $derived(this.project !== null && JSON.stringify(this.project) !== this.savedSnapshot);
  running = $derived(this.run?.status === "running" || this.run?.status === "paused");
  tokens = $derived<Token[]>(this.project?.tokens ?? []);
  lineCount = $derived(new Set(this.tokens.map((t) => t.lineIndex)).size);
  hasRhymes = $derived(this.tokens.some((t) => t.rhymeIndex !== null));

  // What Undo and Redo would do, or null if there's nothing to (or a step is running)
  private ownHistory = $derived(this.history.project === this.project ? this.history : null);
  undoLabel = $derived(!this.running ? (this.ownHistory?.undo.at(-1)?.label ?? null) : null);
  redoLabel = $derived(!this.running ? (this.ownHistory?.redo.at(-1)?.label ?? null) : null);

  // The project's model, if it's one whisper.cpp offers
  chosenModel = $derived(this.project ? (this.models.find((m) => m.path === this.project?.model.path) ?? null) : null);
  analyzeErrors = $derived.by(() => {
    if (!this.project) {
      return [];
    }
    const errors = validateForAnalyze(this.project);
    if (this.chosenModel && !this.chosenModel.installed) {
      errors.push({ field: "model.path", message: "isn't installed yet; download it first" });
    }
    return errors;
  });
  rhymeErrors = $derived(this.project ? validateForRhyme(this.project) : []);
  exportErrors = $derived(this.project ? validateForExport(this.project) : []);

  // The song's length: measured by the engine or the player if known, otherwise as far as the words go
  durationMs = $derived.by(() => {
    const length = this.project?.audio.length;
    if (length) {
      return length * 1000;
    }
    if (this.audioDurationMs) {
      return this.audioDurationMs;
    }
    return this.tokens.length > 0 ? this.tokens[this.tokens.length - 1].endMs : 0;
  });

  // In the app the song can play before its length is known: it's measured as it loads
  canPlay = $derived(
    this.project !== null &&
      !this.running &&
      (this.durationMs > 0 || (this.player !== null && this.project.audio.path.trim() !== "")),
  );

  // Rhyme groups in use, with the indexes of their words
  groups = $derived.by(() => {
    const groups = new Map<number, number[]>();
    this.tokens.forEach((token, i) => {
      if (token.rhymeIndex !== null) {
        groups.set(token.rhymeIndex, [...(groups.get(token.rhymeIndex) ?? []), i]);
      }
    });
    return [...groups.entries()].sort((a, b) => a[0] - b[0]).map(([group, words]) => ({ group, words }));
  });

  displayName = $derived.by(() => {
    if (!this.project) {
      return "";
    }
    return this.fileName ?? (this.project.header.title.trim() || "Untitled project");
  });

  stepState(id: StepId): StepState {
    if (!this.project) {
      return "todo";
    }
    const running = this.run && this.running ? this.run.step : null;
    switch (id) {
      case "project":
        return this.analyzeErrors.length > 0 ? "attention" : "done";
      case "transcribe":
        return running === "analyze" ? "running" : this.tokens.length > 0 ? "done" : "todo";
      case "lyrics":
        return this.tokens.length > 0 ? "done" : "todo";
      case "rhymes":
        if (running === "rhyme") {
          return "running";
        }
        if (this.rhymesOutOfDate) {
          return "attention";
        }
        return this.hasRhymes ? "done" : "todo";
      case "export":
        return running === "export" ? "running" : this.exported ? "done" : "todo";
    }
  }

  // Problems with one setting, from any step's checks
  errorsFor(field: string): string[] {
    const messages = new Set<string>();
    for (const list of [this.analyzeErrors, this.rhymeErrors, this.exportErrors]) {
      for (const error of list) {
        if (error.field === field) {
          messages.add(error.message);
        }
      }
    }
    return [...messages];
  }

  // --- Notices and confirmation

  notify(message: string) {
    this.notice = message;
    if (this.noticeTimer) {
      clearTimeout(this.noticeTimer);
    }
    this.noticeTimer = setTimeout(() => (this.notice = ""), 7000);
  }

  // Runs an action that closes the project, asking first if that would lose anything
  private leaveProject(action: () => void) {
    if (this.running) {
      this.notify("Wait for the running step to finish, or cancel it first.");
      return;
    }
    if (!this.dirty) {
      action();
      return;
    }
    this.confirm = {
      title: `Save changes to ${this.displayName}?`,
      body: "Your changes will be lost if you don't save them.",
      confirmLabel: "Save",
      action: async () => {
        if (await this.save()) {
          action();
        }
      },
      alternative: { label: "Don't save", action },
    };
  }

  acceptConfirm() {
    const action = this.confirm?.action;
    this.confirm = null;
    action?.();
  }

  chooseAlternative() {
    const action = this.confirm?.alternative?.action;
    this.confirm = null;
    action?.();
  }

  cancelConfirm() {
    const cancel = this.confirm?.cancel;
    this.confirm = null;
    cancel?.();
  }

  // Asks a yes-or-no question, answering false if it's cancelled
  private ask(request: Omit<ConfirmRequest, "action" | "cancel">): Promise<boolean> {
    return new Promise((resolve) => {
      this.confirm = { ...request, action: () => resolve(true), cancel: () => resolve(false) };
    });
  }

  // --- Opening and closing

  private open(project: ProjectFile, filePath: string | null, fileName: string | null, savedSnapshot: string) {
    this.stopPlayback();
    this.project = project;
    this.filePath = filePath;
    this.fileName = fileName;
    this.savedSnapshot = savedSnapshot;
    this.step = "project";
    this.selectedWord = 0;
    this.rhymesOutOfDate = false;
    this.exported = false;
    this.exportPath = "";
    this.run = null;
  }

  newProject() {
    this.leaveProject(async () => {
      const project = defaultProject();
      project.cmudict = await findDefaultCmudict();
      useFont(project, await standardFont());
      this.open(project, null, null, JSON.stringify(project));
    });
  }

  openSampleProject() {
    this.leaveProject(async () => {
      const project = sampleProject();
      useFont(project, await standardFont()); // Its font may not exist on this system
      this.open(project, null, "county-line.rsans", JSON.stringify(project));
    });
  }

  openProject() {
    if (!isTauri()) {
      this.notify("Opening project files needs the desktop app. Try the sample project here.");
      return;
    }
    this.leaveProject(async () => {
      const { open } = await import("@tauri-apps/plugin-dialog");
      const chosen = await open({
        title: "Open project",
        defaultPath: this.filePath ? (folderOf(this.filePath) ?? undefined) : undefined,
        filters: [{ name: "RSANS projects", extensions: ["rsans", "json"] }],
      });
      if (typeof chosen !== "string") {
        return;
      }
      try {
        const project = await invoke<ProjectFile>("open_project", { path: chosen });
        this.open(project, chosen, baseName(chosen), JSON.stringify(project));
      } catch (error) {
        this.notify(`Can't open ${baseName(chosen)}: ${errorText(error)}`);
      }
    });
  }

  // Saves to the project's file, asking where first if it has none. Answers
  // whether it was saved.
  async save(): Promise<boolean> {
    if (!this.project) {
      return false;
    }
    if (!this.filePath) {
      return this.saveAs();
    }
    return this.writeProject(this.filePath, true);
  }

  // Saves to a file chosen now, which becomes the project's file
  async saveAs(): Promise<boolean> {
    if (!this.project) {
      return false;
    }
    if (!isTauri()) {
      this.notify("Saving needs the desktop app. Nothing has been written to disk.");
      return false;
    }
    const { save } = await import("@tauri-apps/plugin-dialog");
    const chosen = await save({
      title: "Save project",
      defaultPath: this.suggestedProjectPath(),
      filters: [{ name: "RSANS projects", extensions: ["rsans"] }],
    });
    if (!chosen) {
      return false;
    }
    // The dialog has already asked about replacing the name it was given, but
    // not about the one with the extension put right
    const path = withProjectExtension(chosen);
    return this.writeProject(path, path === chosen || path === this.filePath);
  }

  private suggestedProjectPath(): string {
    if (this.filePath) {
      return withProjectExtension(this.filePath);
    }
    const name = (fileNameFrom(this.project?.header.title ?? "") || "untitled") + PROJECT_EXTENSION;
    const folder = folderOf(this.project?.audio.path ?? "");
    return folder ? `${folder}/${name}` : name;
  }

  private async writeProject(path: string, replace: boolean): Promise<boolean> {
    if (!this.project) {
      return false;
    }
    // What's saved is the project as it is now, even if it changes while saving
    const snapshot = JSON.stringify(this.project);
    try {
      let saved = await invoke<boolean>("save_project", { path, project: JSON.parse(snapshot), replace });
      if (!saved) {
        const confirmed = await this.ask({
          title: `Replace ${baseName(path)}?`,
          body: `A file named ${baseName(path)} already exists in that folder. Saving replaces it.`,
          confirmLabel: "Replace",
        });
        if (!confirmed) {
          return false;
        }
        saved = await invoke<boolean>("save_project", { path, project: JSON.parse(snapshot), replace: true });
      }
    } catch (error) {
      this.notify(errorText(error));
      return false;
    }
    this.filePath = path;
    this.fileName = baseName(path);
    this.savedSnapshot = snapshot;
    this.notify(`Saved ${baseName(path)}`);
    return true;
  }

  closeProject() {
    this.leaveProject(() => {
      this.stopPlayback();
      this.project = null;
      this.filePath = null;
      this.fileName = null;
      this.run = null;
    });
  }

  quit() {
    this.leaveProject(async () => {
      if (isTauri()) {
        this.windowClosing = true;
        const { getCurrentWindow } = await import("@tauri-apps/api/window");
        await getCurrentWindow().destroy();
      }
    });
  }

  // The window's close button asks about unsaved changes as Quit does
  async watchWindowClose() {
    if (!isTauri()) {
      return;
    }
    const { getCurrentWindow } = await import("@tauri-apps/api/window");
    await getCurrentWindow().onCloseRequested((event) => {
      if (!this.windowClosing && (this.dirty || this.running)) {
        event.preventDefault();
        this.quit();
      }
    });
  }

  goToStep(id: StepId) {
    if (this.project) {
      this.step = id;
    }
  }

  // --- Running steps

  canRun(kind: RunKind): boolean {
    if (!this.project || this.running) {
      return false;
    }
    switch (kind) {
      case "analyze":
        return this.analyzeErrors.length === 0;
      case "rhyme":
        return this.rhymeErrors.length === 0;
      case "export":
        return this.exportErrors.length === 0 && this.exportPath.trim() !== "";
    }
  }

  // What's stopping a step from running
  errorsForRun(kind: RunKind): ValidationError[] {
    const errors = {
      analyze: this.analyzeErrors,
      rhyme: this.rhymeErrors,
      export: this.exportErrors,
    }[kind];
    return errors;
  }

  async chooseExportPath() {
    if (!isTauri()) {
      this.notify("File dialogs need the desktop app. Type a path here.");
      return;
    }
    const { save } = await import("@tauri-apps/plugin-dialog");
    const chosen = await save({
      title: "Save video as",
      defaultPath: this.exportPath || this.suggestedExportPath() || undefined,
      filters: [{ name: "MP4 video", extensions: ["mp4"] }],
    });
    if (chosen) {
      this.exportPath = /\.mp4$/i.test(chosen) ? chosen : `${chosen}.mp4`;
    }
  }

  // Named after the project, in its folder once it's saved
  suggestedExportPath(): string {
    const base = fileNameFrom((this.fileName ?? this.project?.header.title ?? "").replace(/\.(rsans|json)$/, ""));
    if (!base) {
      return "";
    }
    const folder = this.filePath ? folderOf(this.filePath) : null;
    return folder ? `${folder}/${base}.mp4` : `${base}.mp4`;
  }

  // Starts a run, asking first if it would replace words you may have corrected
  start(kind: RunKind) {
    if (!this.canRun(kind)) {
      return;
    }
    if (kind === "analyze" && this.tokens.length > 0) {
      this.confirm = {
        title: "Replace the words?",
        body: "Transcribing again replaces the words, along with any corrections and rhyme groups you've made.",
        confirmLabel: "Transcribe again",
        action: () => void this.execute(kind),
      };
      return;
    }
    void this.execute(kind);
  }

  private async execute(kind: RunKind) {
    this.stopPlayback();
    const plan: EngineStep[] = [kind];
    const run: RunState = {
      kind,
      label: RUN_LABELS[kind],
      plan,
      step: plan[0],
      stage: null,
      stagesSeen: [],
      fraction: 0,
      log: [],
      status: "running",
      error: null,
    };
    this.run = run;

    for (const step of plan) {
      const state = this.run;
      if (!state || !this.project) {
        return;
      }
      state.step = step;
      state.stage = null;
      state.stagesSeen = [];
      state.fraction = 0;

      const output = step === "export" ? this.exportPath : null;
      const snapshot = JSON.parse(JSON.stringify(this.project)) as ProjectFile;
      this.engineRun = engine.run(step, snapshot, output, this.settings.ffmpegPath, (event) => this.onEngineEvent(event));
      const result = await this.engineRun.finished;
      this.engineRun = null;

      const current = this.run;
      if (!result || !this.project || !current || current.status === "cancelled" || current.status === "failed") {
        return;
      }
      if (step === "analyze") {
        this.remember("transcribe");
        this.project.tokens = result.tokens;
        this.project.audio.length = result.audio.length;
        this.selectedWord = 0;
        this.rhymesOutOfDate = false;
        this.exported = false;
      } else if (step === "rhyme") {
        this.remember("detect rhymes");
        this.project.tokens = result.tokens;
        this.rhymesOutOfDate = false;
        this.exported = false;
      } else {
        this.exported = true;
        this.exportedPath = output ?? "";
      }
    }

    if (this.run) {
      this.run.status = "done";
    }
  }

  // Plays the exported video in the system's default player
  async openExportedVideo() {
    if (!isTauri() || !this.exportedPath) {
      return;
    }
    try {
      await invoke("open_video", { path: this.exportedPath });
    } catch (error) {
      this.notify(errorText(error));
    }
  }

  private onEngineEvent(event: EngineEvent) {
    const run = this.run;
    if (!run) {
      return;
    }
    switch (event.event) {
      case "stage":
        run.stage = event.stage;
        run.stagesSeen = [...run.stagesSeen, event.stage];
        run.fraction = 0;
        break;
      case "progress":
        run.fraction = event.fraction;
        break;
      case "log":
        run.log = [...run.log, event.message].slice(-500);
        break;
      case "error":
        run.status = "failed";
        run.error = event.message;
        break;
      case "cancelled":
        run.status = "cancelled";
        break;
      case "done":
        break;
    }
  }

  pauseRun() {
    if (this.run?.status === "running") {
      this.engineRun?.pause();
      this.run.status = "paused";
    }
  }

  resumeRun() {
    if (this.run?.status === "paused") {
      this.engineRun?.resume();
      this.run.status = "running";
    }
  }

  cancelRun() {
    this.engineRun?.resume();
    this.engineRun?.cancel();
  }

  // --- Editing words. Waits while a step runs, since it replaces the words.

  selectWord(index: number) {
    if (this.tokens.length > 0) {
      this.selectedWord = Math.min(Math.max(index, 0), this.tokens.length - 1);
    }
  }

  setWordText(index: number, text: string) {
    const token = this.tokens[index];
    if (token && !this.running && token.text !== text) {
      this.remember("edit word", `text:${token.id}`);
      token.text = text;
      this.wordsChanged();
    }
  }

  setWordRhyme(index: number, group: number | null) {
    const token = this.tokens[index];
    if (token && !this.running && token.rhymeIndex !== group) {
      this.remember("change rhyme group");
      token.rhymeIndex = group;
      this.exported = false;
    }
  }

  // Takes every word out of its rhyme group, asking first
  clearRhymes() {
    if (!this.hasRhymes || this.running) {
      return;
    }
    const groups = this.groups.length;
    this.confirm = {
      title: "Remove all rhymes?",
      body: `This takes every word out of its rhyme group, removing all ${groups} group${groups === 1 ? "" : "s"}, including any you've set by hand.`,
      confirmLabel: "Remove all rhymes",
      action: () => {
        this.remember("remove all rhymes");
        for (const token of this.tokens) {
          token.rhymeIndex = null;
        }
        this.rhymesOutOfDate = false;
        this.exported = false;
      },
    };
  }

  newRhymeGroup(): number {
    return this.tokens.reduce((next, t) => Math.max(next, (t.rhymeIndex ?? -1) + 1), 0);
  }

  nudgeWord(index: number, what: "start" | "end" | "move", deltaMs: number) {
    const token = this.tokens[index];
    if (!token || this.running) {
      return;
    }
    this.remember("nudge word", `nudge:${token.id}:${what}`);
    const songEnd = this.project?.audio.length ? this.durationMs : Number.POSITIVE_INFINITY;
    const previous: Token | undefined = this.tokens[index - 1];
    const next: Token | undefined = this.tokens[index + 1];
    // Nudged into a neighbor, the word takes over that part of it, leaving it at
    // least MIN_WORD_MS long; nudged away, a gap opens and the neighbor stays put.
    // (Never past where it already is, if words overlapped before.)
    const earliestStart = Math.min(previous ? Math.min(previous.endMs, previous.startMs + MIN_WORD_MS) : 0, token.startMs);
    const latestEnd = Math.max(next ? Math.max(next.startMs, next.endMs - MIN_WORD_MS) : songEnd, token.endMs);

    if (what === "start") {
      token.startMs = Math.min(Math.max(token.startMs + deltaMs, earliestStart), token.endMs);
    } else if (what === "end") {
      token.endMs = Math.min(Math.max(token.endMs + deltaMs, token.startMs), latestEnd);
    } else {
      const shift = Math.min(Math.max(deltaMs, earliestStart - token.startMs), latestEnd - token.endMs);
      token.startMs += shift;
      token.endMs += shift;
    }
    // The word before ends where this one now starts, unless its end was set by
    // hand and still stops short; running into it overrides that
    if (previous && what !== "end" && (!previous.endSet || previous.endMs > token.startMs)) {
      previous.endMs = Math.max(token.startMs, previous.startMs);
      delete previous.endSet;
    }
    if (next && what === "end") {
      // Pushed later, the next word starts where this ends; pulled earlier, the
      // gap is this word's end set by hand
      if (next.startMs < token.endMs) {
        next.startMs = Math.min(token.endMs, next.endMs);
      }
      if (token.endMs < next.startMs) {
        token.endSet = true;
      } else {
        delete token.endSet;
      }
    } else if (next && what === "move" && (!token.endSet || next.startMs < token.endMs)) {
      next.startMs = Math.min(token.endMs, next.endMs);
      delete token.endSet;
    } else if (what === "end") {
      token.endSet = true; // The last word: there's no next word to meet
    }
    // The words around it run into the word after them, unless set by hand
    for (const k of [index - 1, index, index + 1]) {
      const word = this.tokens[k];
      const following = this.tokens[k + 1];
      if (word && following && !word.endSet && following.startMs >= word.startMs) {
        word.endMs = following.startMs;
      }
    }
    this.exported = false;
  }

  deleteWord(index: number) {
    if (!this.project || this.running || !this.tokens[index]) {
      return;
    }
    this.remember("delete word");
    this.project.tokens.splice(index, 1);
    this.selectWord(index);
    this.wordsChanged();
  }

  // Adds a word next to the selected one, on its line, with timing fitted from
  // its neighbours in the same way as the engine's ProjectForm::insertToken
  addWord(after: boolean): number | null {
    if (!this.project || this.running || this.tokens.length === 0) {
      return null;
    }
    this.remember("add word");
    const tokens = this.project.tokens;
    const index = this.selectedWord + (after ? 1 : 0);
    const lineIndex = tokens[this.selectedWord].lineIndex;
    const before: Token | undefined = tokens[index - 1];
    const next: Token | undefined = tokens[index];
    const besideBefore = before !== undefined && (before.lineIndex === lineIndex || next === undefined || next.lineIndex !== lineIndex);

    let startMs = 0;
    let endMs = 0;
    const gap = before && next ? next.startMs - before.endMs : 0;
    if (gap > 0 && before && next) {
      const length = Math.min(gap, NUDGE_LIMIT_MS);
      startMs = besideBefore ? before.endMs : next.startMs - length;
      endMs = startMs + length;
    } else if (besideBefore && before) {
      const middle = before.startMs + Math.floor((before.endMs - before.startMs) / 2);
      startMs = middle;
      endMs = before.endMs;
      before.endMs = middle;
    } else if (next) {
      const middle = next.startMs + Math.floor((next.endMs - next.startMs) / 2);
      startMs = next.startMs;
      endMs = middle;
      next.startMs = middle;
    }

    const id = tokens.reduce((highest, t) => Math.max(highest, t.id + 1), 0);
    tokens.splice(index, 0, { id, text: "word", startMs, endMs, lineIndex, rhymeIndex: null });
    this.selectedWord = index;
    this.wordsChanged();
    return index;
  }

  // --- Syncing words by hand

  // Sets a word's start where it's sung and pins it there as an anchor. The
  // words between it and the anchors either side are stretched to fit, ends
  // and all; past the last anchor they shift with it, and before the first
  // they're only pushed back where they'd overlap.
  anchorWordStart(index: number, startMs: number) {
    const tokens = this.tokens;
    const token = tokens[index];
    if (!token || this.running) {
      return;
    }
    const newStart = Math.round(Math.max(0, startMs));
    const before = tokens.findLastIndex((t, i) => i < index && t.anchored);
    const after = tokens.findIndex((t, i) => i > index && t.anchored);
    if (before >= 0 && newStart <= tokens[before].startMs) {
      this.notify(`That's before "${tokens[before].text}", set at ${formatTime(tokens[before].startMs, true)}. Clear that one first.`);
      return;
    }
    if (after >= 0 && newStart >= tokens[after].startMs) {
      this.notify(`That's after "${tokens[after].text}", set at ${formatTime(tokens[after].startMs, true)}. Clear that one first.`);
      return;
    }
    this.remember("set word start");
    const oldStart = token.startMs;
    const songEnd = this.project?.audio.length ? this.durationMs : Number.POSITIVE_INFINITY;

    // Before it: from the anchor behind to this word, or pushed back if there's none
    if (before >= 0) {
      const anchor = tokens[before];
      const words = tokens.slice(before + 1, index);
      fitBetween(anchor, words, anchor.startMs, oldStart, anchor.startMs, newStart);
    } else {
      let limit = newStart;
      for (let i = index - 1; i >= 0 && tokens[i].endMs > limit; i--) {
        const length = tokens[i].endMs - tokens[i].startMs;
        tokens[i].endMs = limit;
        tokens[i].startMs = Math.max(0, Math.min(tokens[i].startMs, limit - length));
        limit = tokens[i].startMs;
      }
    }

    // It and after it: up to the anchor ahead, or shifted along if there's none
    if (after >= 0) {
      const words = tokens.slice(index + 1, after);
      token.startMs = newStart;
      fitBetween(token, words, oldStart, tokens[after].startMs, newStart, tokens[after].startMs);
    } else {
      // Shifted along, unless that would run past the end of the song, where
      // they'd pile up with no length, or they're piled up there already: then
      // they share what's left of the song evenly
      const shift = newStart - oldStart;
      const rest = tokens.slice(index);
      const last = rest[rest.length - 1];
      const overflows = Math.max(...rest.map((t) => t.endMs)) + shift > songEnd;
      const piledAtEnd = rest.length > 1 && last.startMs >= songEnd;
      if ((overflows || piledAtEnd) && newStart < songEnd) {
        spreadEvenly(rest, newStart, songEnd);
      } else {
        for (const t of rest) {
          t.startMs = Math.min(t.startMs + shift, songEnd);
          t.endMs = Math.min(t.endMs + shift, songEnd);
        }
        token.startMs = newStart;
      }
    }

    token.anchored = true;
    this.exported = false;
  }

  // At the playhead, as heard: playing, or stopped where the word begins
  setWordStartAtPlayhead(index = this.selectedWord) {
    this.anchorWordStart(index, this.playheadMs);
  }

  // Throws away the words' timings, keeping the words, lines and rhyme groups:
  // each word gets an equal share of the song, ready to sync by hand
  resetTimings() {
    if (this.tokens.length === 0 || this.running) {
      return;
    }
    this.confirm = {
      title: "Reset the timings?",
      body: "This keeps the words, lines and rhyme groups, but throws away when each word is sung, including starts you've set by hand. The words are spread evenly across the song, ready to sync with S.",
      confirmLabel: "Reset timings",
      action: () => {
        this.remember("reset timings");
        const tokens = this.tokens;
        const songMs = this.durationMs || tokens.length * 500; // Half a second each if the length isn't known
        const slot = songMs / tokens.length;
        tokens.forEach((token, i) => {
          token.startMs = Math.round(i * slot);
          token.endMs = Math.round((i + 1) * slot);
          delete token.anchored;
          delete token.endSet;
        });
        this.exported = false;
      },
    };
  }

  // Lets syncing move the word again
  clearAnchor(index: number) {
    const token = this.tokens[index];
    if (token?.anchored && !this.running) {
      this.remember("unpin word");
      delete token.anchored;
    }
  }

  // The words of the line a word is on: from start up to, not including, end
  private lineAround(index: number): { start: number; end: number } {
    const tokens = this.tokens;
    let start = index;
    while (start > 0 && tokens[start - 1].lineIndex === tokens[index].lineIndex) {
      start--;
    }
    let end = index + 1;
    while (end < tokens.length && tokens[end].lineIndex === tokens[index].lineIndex) {
      end++;
    }
    return { start, end };
  }

  // Whether a move would change anything: there's a line to move to, or words to leave behind
  canMoveWordLine(index: number, move: LineMove): boolean {
    if (this.running || !this.tokens[index]) {
      return false;
    }
    const { start, end } = this.lineAround(index);
    return {
      up: start > 0,
      down: end < this.tokens.length,
      "new-above": index + 1 < end,
      "new-below": index > start,
    }[move];
  }

  // How many other words go with the word, keeping the lyrics in order
  wordsMovedWith(index: number, move: LineMove): number {
    if (!this.tokens[index]) {
      return 0;
    }
    const { start, end } = this.lineAround(index);
    return move === "up" || move === "new-above" ? index - start : end - index - 1;
  }

  moveWordLine(index: number, move: LineMove) {
    if (!this.canMoveWordLine(index, move)) {
      return;
    }
    this.remember("move word to another line");
    const tokens = this.tokens;
    // Where each line starts; a move shifts the breaks between them
    const starts = new Set<number>([0]);
    tokens.forEach((token, i) => {
      if (i > 0 && token.lineIndex !== tokens[i - 1].lineIndex) {
        starts.add(i);
      }
    });
    const { start, end } = this.lineAround(index);
    if (move === "up") {
      starts.delete(start); // It and the words before it join the line above
      if (index + 1 < end) {
        starts.add(index + 1);
      }
    } else if (move === "down") {
      starts.delete(end); // It and the words after it join the line below
      starts.add(index);
    } else if (move === "new-above") {
      starts.add(index + 1);
    } else {
      starts.add(index);
    }
    // Numbered from 0 in order, which also tidies any gaps
    let line = -1;
    tokens.forEach((token, i) => {
      if (starts.has(i)) {
        line++;
      }
      token.lineIndex = line;
    });
    this.wordsChanged();
  }

  // --- Undo and redo

  // Keeps the words as they are, before an edit. Edits with the same key one
  // after another (typing into a word, nudging it again) are undone together.
  private remember(label: string, key: string | null = null) {
    if (!this.project) {
      return;
    }
    if (key !== null && key === this.lastEditKey && this.ownHistory) {
      return;
    }
    this.lastEditKey = key;
    const undo = this.ownHistory?.undo ?? [];
    this.history = { project: this.project, undo: [...undo.slice(-(UNDO_LIMIT - 1)), this.snapshotWords(label)], redo: [] };
  }

  private snapshotWords(label: string): WordsSnapshot {
    return {
      label,
      tokens: $state.snapshot(this.project?.tokens ?? []),
      selectedWord: this.selectedWord,
      rhymesOutOfDate: this.rhymesOutOfDate,
    };
  }

  private restoreWords(snapshot: WordsSnapshot) {
    if (this.project) {
      this.project.tokens = structuredClone(snapshot.tokens);
      this.selectedWord = Math.min(snapshot.selectedWord, Math.max(0, snapshot.tokens.length - 1));
      this.rhymesOutOfDate = snapshot.rhymesOutOfDate;
      this.exported = false;
      this.lastEditKey = null;
    }
  }

  undo() {
    const history = this.ownHistory;
    const snapshot = history?.undo.at(-1);
    if (!history || !snapshot || this.running) {
      return;
    }
    this.history = { project: this.project, undo: history.undo.slice(0, -1), redo: [...history.redo, this.snapshotWords(snapshot.label)] };
    this.restoreWords(snapshot);
  }

  redo() {
    const history = this.ownHistory;
    const snapshot = history?.redo.at(-1);
    if (!history || !snapshot || this.running) {
      return;
    }
    this.history = { project: this.project, undo: [...history.undo, this.snapshotWords(snapshot.label)], redo: history.redo.slice(0, -1) };
    this.restoreWords(snapshot);
  }

  private wordsChanged() {
    this.exported = false;
    if (this.hasRhymes) {
      this.rhymesOutOfDate = true;
    }
  }

  // --- Settings and Whisper models

  // Reads the settings in use and lists the models, at startup
  async loadSettings() {
    if (!isTauri()) {
      return;
    }
    try {
      const settings = await invoke<{ ffmpegPath: string; whisperDir: string }>("load_settings");
      this.settings = { ffmpegPath: settings.ffmpegPath, whisperDir: settings.whisperDir };
    } catch (error) {
      this.notify(`Couldn't read the settings: ${errorText(error)}`);
    }
    await this.refreshModels();
  }

  // Changes a setting and saves it shortly after typing stops. Only the setting
  // edited is saved, as in the terminal UI.
  setSetting(name: "ffmpegPath" | "whisperDir", value: string) {
    this.settings[name] = value;
    this.saveSettingSoon(name, value);
  }

  private saveSettingSoon(name: SettingName, value: string) {
    if (!isTauri()) {
      return;
    }
    clearTimeout(this.settingTimers.get(name));
    this.settingTimers.set(
      name,
      setTimeout(() => {
        this.settingTimers.delete(name);
        invoke("save_setting", { setting: name, value }).catch((error) => this.notify(errorText(error)));
        if (name === "whisperDir") {
          void this.refreshModels();
        }
      }, SETTING_SAVE_DELAY_MS),
    );
  }

  async refreshModels() {
    if (!isTauri()) {
      return;
    }
    const request = ++this.modelsRequest;
    const models = await invoke<WhisperModel[]>("whisper_models", { whisperDir: this.settings.whisperDir }).catch(() => []);
    if (request === this.modelsRequest) {
      this.models = models;
      this.modelsListed = true;
    }
  }

  modelDownloading = $derived(this.download?.status === "running");

  // Uses a model, installed or not: one that isn't can then be downloaded
  chooseModel(name: string) {
    const model = this.models.find((m) => m.name === name);
    if (model && this.project) {
      this.project.model.path = model.path;
    }
  }

  // Downloads the project's model with whisper.cpp's download script, when it isn't installed
  downloadChosenModel() {
    const model = this.chosenModel;
    if (!model || model.installed) {
      return;
    }
    if (this.modelDownloading) {
      this.notify("Wait for the model that's downloading, or cancel it first.");
      return;
    }
    void this.downloadModel(model);
  }

  private async downloadModel(model: WhisperModel) {
    const project = this.project;
    const state: DownloadState = { name: model.name, stage: null, fraction: 0, log: [], status: "running", error: null };
    this.download = state;
    const events = new Channel<DownloadEvent>();
    events.onmessage = (event) => {
      const download = this.download;
      if (!download || download.name !== model.name) {
        return;
      }
      switch (event.event) {
        case "stage":
          download.stage = event.stage;
          break;
        case "progress":
          download.fraction = event.fraction;
          break;
        case "log":
          download.log = [...download.log, event.message].slice(-200);
          break;
        case "error":
          download.status = "failed";
          download.error = event.message;
          break;
        case "cancelled":
          download.status = "cancelled";
          break;
        case "done":
          download.status = "done";
          break;
      }
    };
    let path: string | null = null;
    try {
      path = await invoke<string | null>("download_model", { whisperDir: this.settings.whisperDir, name: model.name, onEvent: events });
    } catch (error) {
      if (this.download) {
        this.download.status = "failed";
        this.download.error = errorText(error);
      }
    }
    await this.refreshModels();
    // Chosen for the project it was downloaded for, if that's still open
    if (path && this.project && this.project === project) {
      this.project.model.path = path;
      this.notify(`Downloaded ${model.name}`);
    }
  }

  cancelDownload() {
    if (this.modelDownloading) {
      invoke("cancel_download").catch(() => {});
    }
  }

  dismissDownload() {
    if (!this.modelDownloading) {
      this.download = null;
    }
  }

  // --- Playback

  constructor() {
    if (this.player) {
      this.player.onEnded = () => this.stopPlayback();
    }
    $effect.root(() => {
      // A dictionary chosen in a project is remembered for new ones, once it's
      // a file. Opening a project doesn't count as choosing its dictionary.
      let seen: { project: ProjectFile | null; cmudict: string | null } = { project: null, cmudict: null };
      $effect(() => {
        const project = this.project;
        const cmudict = project?.cmudict ?? null;
        const edited = project !== null && project === seen.project && cmudict !== seen.cmudict;
        seen = { project, cmudict };
        if (edited && cmudict) {
          untrack(() => this.saveSettingSoon("cmudictPath", cmudict));
        }
      });
      // A different audio file, or project, stops the song and loads the new one when next played
      $effect(() => {
        void this.project?.audio.path;
        untrack(() => {
          this.stopPlayback();
          this.player?.unload();
          this.audioDurationMs = null;
        });
      });
    });
  }

  // Words highlighted right now: only while the song plays or is paused
  isBeingSung(token: Token): boolean {
    return this.playback !== "stopped" && token.startMs <= this.playheadMs && this.playheadMs < token.endMs;
  }

  togglePlayback() {
    if (this.playback === "playing" || this.audioLoading) {
      this.pausePlayback();
    } else {
      void this.play();
    }
  }

  private async play() {
    if (!this.project || this.running) {
      return;
    }
    const player = this.player;
    if (!player) {
      this.playSilently();
      return;
    }
    const path = this.project.audio.path.trim();
    if (!path) {
      this.notify("Choose the song's audio file on the Project step to play it.");
      return;
    }

    const request = ++this.playRequest;
    if (!player.isLoaded(path)) {
      this.audioLoading = true;
      try {
        await player.load(path);
      } catch (error) {
        if (request === this.playRequest) {
          this.notify(`Can't play the audio file: ${error instanceof Error ? error.message : String(error)}`);
        }
        return;
      } finally {
        if (request === this.playRequest) {
          this.audioLoading = false;
        }
      }
      if (request !== this.playRequest) {
        return;
      }
      this.audioDurationMs = player.durationMs;
    }

    if (this.playheadMs >= this.durationMs) {
      this.playheadMs = 0;
    }
    player.play(this.playheadMs);
    this.playback = "playing";
    this.followPlayer();
  }

  // Moves the playhead with the song, once per frame drawn
  private followPlayer() {
    const player = this.player;
    if (!player || this.playbackFrame !== null) {
      return;
    }
    const step = () => {
      if (this.playback !== "playing") {
        this.playbackFrame = null;
        return;
      }
      this.playheadMs = player.positionMs();
      this.playbackFrame = requestAnimationFrame(step);
    };
    this.playbackFrame = requestAnimationFrame(step);
  }

  private playSilently() {
    if (this.durationMs <= 0) {
      return;
    }
    this.playback = "playing";
    this.playbackLastTick = performance.now();
    this.playbackTimer = setInterval(() => {
      const now = performance.now();
      this.playheadMs += now - this.playbackLastTick;
      this.playbackLastTick = now;
      if (this.playheadMs >= this.durationMs) {
        this.stopPlayback();
      }
    }, 40);
  }

  // Stops whatever moves the playhead, including a play still loading its audio
  private halt() {
    this.playRequest += 1;
    this.audioLoading = false;
    if (this.playbackTimer) {
      clearInterval(this.playbackTimer);
      this.playbackTimer = null;
    }
    if (this.playbackFrame !== null) {
      cancelAnimationFrame(this.playbackFrame);
      this.playbackFrame = null;
    }
  }

  private pausePlayback() {
    this.halt();
    if (this.player?.playing) {
      this.player.pause();
      this.playheadMs = this.player.positionMs();
    }
    this.playback = this.playback === "stopped" ? "stopped" : "paused";
  }

  stopPlayback() {
    this.halt();
    this.player?.stop();
    this.playback = "stopped";
    this.playheadMs = 0;
  }

  seek(ms: number) {
    this.playheadMs = Math.min(Math.max(ms, 0), this.durationMs);
    this.playbackLastTick = performance.now();
    if (this.player?.playing) {
      this.player.play(this.playheadMs);
    } else if (this.playback === "stopped") {
      this.playback = "paused";
    }
  }

  // Space on a word: pauses if playing, leaving the playhead where it was (to
  // set a word's start there with S), otherwise plays from that word
  playFromWordOrPause() {
    if (this.playback === "playing" || this.audioLoading) {
      this.pausePlayback();
      return;
    }
    const token = this.tokens[this.selectedWord];
    this.halt();
    this.player?.pause();
    this.playheadMs = token ? token.startMs : 0;
    void this.play();
  }
}

export const ws = new Workspace();

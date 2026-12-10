// Plays the project's audio file. The backend reads the file and the webview
// decodes it whole with the Web Audio API, so the position comes from the same
// clock the sound does and the highlighted words keep in step with it.

import { invoke } from "@tauri-apps/api/core";

export class AudioPlayer {
  private context: AudioContext | null = null;
  private buffer: AudioBuffer | null = null;
  private loadedPath: string | null = null;
  private loading: Promise<AudioBuffer> | null = null;
  private loadingPath: string | null = null;
  private source: AudioBufferSourceNode | null = null;
  private startedAt = 0; // Context time at which offsetMs was playing
  private offsetMs = 0;

  // Called when the song plays to its end by itself
  onEnded: () => void = () => {};

  get playing(): boolean {
    return this.source !== null;
  }

  get durationMs(): number | null {
    return this.buffer ? this.buffer.duration * 1000 : null;
  }

  private audioContext(): AudioContext {
    this.context ??= new AudioContext();
    return this.context;
  }

  // Reads and decodes the file, unless it's the one already loaded
  async load(path: string): Promise<void> {
    if (this.loadedPath === path && this.buffer) {
      return;
    }
    if (this.loadingPath !== path || !this.loading) {
      this.loadingPath = path;
      this.loading = invoke<ArrayBuffer>("read_audio", { path }).then((data) => this.audioContext().decodeAudioData(data));
    }
    const loading = this.loading;
    try {
      const buffer = await loading;
      // A different file may have been asked for while this one loaded
      if (this.loading === loading) {
        this.stop();
        this.buffer = buffer;
        this.loadedPath = path;
      }
    } finally {
      if (this.loading === loading) {
        this.loading = null;
        this.loadingPath = null;
      }
    }
  }

  // Forgets the loaded file, after the project's audio changes
  unload() {
    this.stop();
    this.buffer = null;
    this.loadedPath = null;
    this.loading = null;
    this.loadingPath = null;
  }

  isLoaded(path: string): boolean {
    return this.loadedPath === path && this.buffer !== null;
  }

  // Where the song is now, as heard: the output's latency is taken off
  positionMs(): number {
    if (!this.source || !this.context) {
      return this.offsetMs;
    }
    const latency = this.context.outputLatency || this.context.baseLatency || 0;
    const elapsed = (this.context.currentTime - this.startedAt - latency) * 1000;
    return Math.min(this.offsetMs + Math.max(elapsed, 0), this.durationMs ?? Infinity);
  }

  play(fromMs: number) {
    if (!this.buffer) {
      return;
    }
    this.halt();
    const context = this.audioContext();
    // A suspended context's clock waits too, so the position stays right while it resumes
    void context.resume();
    const source = context.createBufferSource();
    source.buffer = this.buffer;
    source.connect(context.destination);
    source.onended = () => {
      // Also fires after stop(), when it's no longer the current source
      if (this.source === source) {
        this.source = null;
        this.offsetMs = this.durationMs ?? 0;
        this.onEnded();
      }
    };
    this.offsetMs = Math.min(Math.max(fromMs, 0), this.durationMs ?? 0);
    this.startedAt = context.currentTime;
    this.source = source;
    source.start(0, this.offsetMs / 1000);
  }

  // Stops the sound and keeps the place
  pause() {
    this.offsetMs = this.positionMs();
    this.halt();
  }

  stop() {
    this.halt();
    this.offsetMs = 0;
  }

  private halt() {
    const source = this.source;
    this.source = null;
    if (source) {
      source.onended = null;
      source.stop();
      source.disconnect();
    }
  }
}

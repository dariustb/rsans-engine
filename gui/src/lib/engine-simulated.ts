// Stands in for the engine while the interface is being designed. It reports
// what the real one reports, at a similar pace, but reads and writes no files:
// the "transcribed" words are always the sample song below.

import type { Engine, EngineEvent, EngineRun } from "./engine";
import { defaultProject, type EngineStep, type ProjectFile, type Token } from "./project";

const SAMPLE_LYRICS = [
  "Headlights fading on the county line",
  "Radio is playing something I call mine",
  "Every mile marker falling like the rain",
  "I keep on driving just to feel the same",
  "Porch light burning where the gravel ends",
  "Old photographs of all my summer friends",
  "Hold on tight until the morning comes",
  "Hear the highway humming like a distant drum",
];

const SONG_START_MS = 1200;
const WORD_MS = 430;
const LINE_GAP_MS = 900;

function sampleTokens(): Token[] {
  const tokens: Token[] = [];
  let time = SONG_START_MS;
  SAMPLE_LYRICS.forEach((line, lineIndex) => {
    for (const text of line.split(" ")) {
      const length = WORD_MS + text.length * 18;
      tokens.push({ id: tokens.length, text, startMs: time, endMs: time + length, lineIndex, rhymeIndex: null });
      time += length + 30;
    }
    time += LINE_GAP_MS;
  });
  return tokens;
}

// The sound of a word's ending, roughly, from its spelling. The real engine
// compares pronunciations from the CMU dictionary.
function rhymeKey(word: string): string {
  const letters = word.toLowerCase().replace(/[^a-z]/g, "");
  const match = letters.match(/[aeiouy]+[^aeiouy]*e?s?$/);
  return match ? match[0] : "";
}

function detectRhymes(tokens: Token[]): Token[] {
  const groups = new Map<string, number[]>();
  tokens.forEach((token, i) => {
    const key = rhymeKey(token.text);
    if (key.length >= 2) {
      groups.set(key, [...(groups.get(key) ?? []), i]);
    }
  });
  const result = tokens.map((token) => ({ ...token, rhymeIndex: null as number | null }));
  let group = 0;
  for (const members of groups.values()) {
    if (members.length >= 2) {
      for (const i of members) {
        result[i].rhymeIndex = group;
      }
      group += 1;
    }
  }
  return result;
}

export const simulatedEngine: Engine = {
  connected: false,

  run(step: EngineStep, project: ProjectFile, output: string | null, _ffmpeg: string, onEvent: (e: EngineEvent) => void): EngineRun {
    let paused = false;
    let cancelled = false;

    class Cancelled extends Error {}

    const wait = async (ms: number) => {
      let remaining = ms;
      while (remaining > 0) {
        if (cancelled) {
          throw new Cancelled();
        }
        await new Promise((resolve) => setTimeout(resolve, 50));
        if (!paused) {
          remaining -= 50;
        }
      }
      if (cancelled) {
        throw new Cancelled();
      }
    };

    const log = (message: string) => onEvent({ event: "log", step, level: "info", message });

    const analyze = async (): Promise<ProjectFile> => {
      onEvent({ event: "stage", step, stage: "converting-audio" });
      log(`Converting ${project.audio.path} to 16 kHz mono`);
      await wait(500);
      onEvent({ event: "stage", step, stage: "loading-model" });
      log(`Loading ${project.model.path}`);
      await wait(700);
      onEvent({ event: "stage", step, stage: "transcribing" });
      // Like Whisper, reports once per window of audio rather than smoothly
      for (const fraction of [0, 0.27, 0.57, 0.86, 1]) {
        onEvent({ event: "progress", step, fraction });
        await wait(fraction === 1 ? 0 : 800);
      }
      const tokens = sampleTokens();
      log(`Transcribed ${tokens.length} words`);
      return { ...project, tokens, audio: { ...project.audio, length: tokens[tokens.length - 1].endMs / 1000 + 3 } };
    };

    const rhyme = async (): Promise<ProjectFile> => {
      onEvent({ event: "stage", step, stage: "detecting-rhymes" });
      log(`Reading ${project.cmudict}`);
      await wait(500);
      onEvent({ event: "progress", step, fraction: 1 });
      return { ...project, tokens: detectRhymes(project.tokens) };
    };

    const render = async (): Promise<ProjectFile> => {
      onEvent({ event: "stage", step, stage: "building-subtitles" });
      await wait(400);
      onEvent({ event: "stage", step, stage: "rendering" });
      log(`Rendering ${project.video.width}x${project.video.height} to ${output}`);
      for (let i = 0; i <= 20; i += 1) {
        onEvent({ event: "progress", step, fraction: i / 20 });
        await wait(i === 20 ? 0 : 150);
      }
      return project;
    };

    const finished = (async () => {
      try {
        const result = await (step === "analyze" ? analyze() : step === "rhyme" ? rhyme() : render());
        onEvent({ event: "done", step, output: output ?? undefined });
        return result;
      } catch (error) {
        if (error instanceof Cancelled) {
          onEvent({ event: "cancelled" });
          return null;
        }
        onEvent({ event: "error", message: String(error), errors: [] });
        return null;
      }
    })();

    return {
      finished,
      pause: () => {
        paused = true;
      },
      resume: () => {
        paused = false;
      },
      cancel: () => {
        cancelled = true;
      },
    };
  },
};

// A filled-in project for trying the app out
export function sampleProject(): ProjectFile {
  const project = defaultProject();
  project.header = {
    ...project.header,
    title: "County Line",
    artist: "The Night Shift",
    fontName: "DejaVu Sans",
    fontPath: "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    media: "samples/county-line-cover.png",
  };
  project.layout = { ...project.layout, fontName: "DejaVu Sans", fontPath: "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf" };
  project.audio.path = "samples/county-line.flac";
  project.model.path = "engine/models/ggml-base.en.bin";
  project.cmudict = "engine/cmudict/cmudict.dict";
  return project;
}

// The project, exactly as it's stored in a .rsans file and read by the engine.

export interface Token {
  id: number;
  text: string;
  startMs: number;
  endMs: number;
  lineIndex: number;
  rhymeIndex: number | null;
  anchored?: boolean; // Its start was set by hand, so syncing other words never moves it
  endSet?: boolean; // Its end was set by hand, so it can stop short of the next word's start
}

export type LyricAlign = "left" | "center";

export interface ProjectFile {
  header: {
    fontName: string;
    fontPath: string;
    title: string;
    titleSize: number;
    artist: string;
    artistSize: number;
    media: string;
    // Where the cover ends and the lyrics begin, in video pixels. Left out for
    // the cover's own height when it fills the width.
    mediaHeight?: number;
    // How far the cover is moved up within that height when it's taller, in
    // video pixels. Left out for none.
    mediaOffset?: number;
    // The header box's color, #RRGGBB. Left out for DEFAULT_HEADER_BACKGROUND.
    background?: string;
    // The title's and artist's color, #RRGGBB. Left out for DEFAULT_TEXT_COLOR.
    textColor?: string;
    // The header box's width in video pixels, centered. Left out to fit the
    // title and artist with padding. Never narrower than the text.
    width?: number;
  };
  audio: { path: string; length: number | null };
  video: { width: number; height: number; background: string };
  // align: how the lines of lyrics sit across the video. Left out for left.
  // textColor: the lyrics' color, #RRGGBB. Left out for DEFAULT_TEXT_COLOR.
  layout: { fontName: string; fontPath: string; fontSize: number; lineHeight: number; align?: LyricAlign; textColor?: string };
  model: { path: string };
  cmudict: string | null;
  colorSwatch: string[];
  tokens: Token[];
}

// The clay header box of projects that don't choose a color, as in the engine
export const DEFAULT_HEADER_BACKGROUND = "#D98B71";
// The title, artist and lyrics of projects that don't choose a color
export const DEFAULT_TEXT_COLOR = "#000000";

export interface ValidationError {
  field: string; // Dotted path matching the JSON keys, e.g. "audio.path"
  message: string;
}

export type EngineStep = "analyze" | "rhyme" | "export";

// The same starting values as the engine's defaultProject()
export function defaultProject(): ProjectFile {
  return {
    header: { fontName: "", fontPath: "", title: "", titleSize: 64, artist: "", artistSize: 36, media: "" },
    audio: { path: "", length: null },
    video: { width: 1080, height: 1920, background: "white" },
    layout: { fontName: "", fontPath: "", fontSize: 48, lineHeight: 60 },
    model: { path: "" },
    cmudict: null,
    colorSwatch: ["#FF8800", "#00AAFF", "#AA55FF", "#33CC66", "#FF3366", "#FFCC00"],
    tokens: [],
  };
}

const HEX_COLOR = /^#[0-9a-fA-F]{6}$/;

// Mirrors the engine's checks, with its messages, so the form can respond as
// you type. It can't tell whether files exist: `rsans-engine validate` replaces this
// once the engine is connected.
export const REQUIRED = "is required";

function checkRequired(errors: ValidationError[], field: string, value: string | null) {
  if (!value || value.trim() === "") {
    errors.push({ field, message: REQUIRED });
  }
}

// A font's name and file are chosen together, so they're one thing to fix
function checkFont(errors: ValidationError[], field: string, font: { fontName: string; fontPath: string }) {
  if (!font.fontName.trim() || !font.fontPath.trim()) {
    errors.push({ field: `${field}.fontName`, message: REQUIRED });
  }
}

function checkPositive(errors: ValidationError[], field: string, value: number) {
  if (!(value > 0)) {
    errors.push({ field, message: "must be greater than 0" });
  }
}

function checkEven(errors: ValidationError[], field: string, value: number) {
  if (value > 0 && value % 2 !== 0) {
    errors.push({ field, message: "must be an even number" });
  }
}

function checkAudio(p: ProjectFile, errors: ValidationError[]) {
  checkRequired(errors, "audio.path", p.audio.path);
}

function checkModel(p: ProjectFile, errors: ValidationError[]) {
  checkRequired(errors, "model.path", p.model.path);
}

function checkTokens(p: ProjectFile, errors: ValidationError[], required: boolean) {
  if (required && p.tokens.length === 0) {
    errors.push({ field: "tokens", message: "no lyrics yet; transcribe the song first" });
  }
  p.tokens.forEach((token, i) => {
    if (token.text.trim() === "") {
      errors.push({ field: `tokens[${i}].text`, message: "a word must not be empty" });
    }
  });
}

function checkVisuals(p: ProjectFile, errors: ValidationError[]) {
  checkRequired(errors, "header.title", p.header.title);
  checkPositive(errors, "header.titleSize", p.header.titleSize);
  checkRequired(errors, "header.artist", p.header.artist);
  checkPositive(errors, "header.artistSize", p.header.artistSize);
  checkFont(errors, "header", p.header);
  checkRequired(errors, "header.media", p.header.media);
  if (p.header.mediaHeight !== undefined) {
    if (p.header.mediaHeight < 0) {
      errors.push({ field: "header.mediaHeight", message: "must not be negative" });
    } else if (p.video.height > 0 && p.header.mediaHeight > p.video.height) {
      errors.push({ field: "header.mediaHeight", message: "must not be more than the video's height" });
    }
  }
  if (p.header.mediaOffset !== undefined && p.header.mediaOffset < 0) {
    errors.push({ field: "header.mediaOffset", message: "must not be negative" });
  }
  checkOptionalColor(errors, "header.background", p.header.background);
  checkOptionalColor(errors, "header.textColor", p.header.textColor);
  if (p.header.width !== undefined) {
    if (p.header.width < 0) {
      errors.push({ field: "header.width", message: "must not be negative" });
    } else if (p.video.width > 0 && p.header.width > p.video.width) {
      errors.push({ field: "header.width", message: "must not be more than the video's width" });
    }
  }
  checkPositive(errors, "video.width", p.video.width);
  checkEven(errors, "video.width", p.video.width);
  checkPositive(errors, "video.height", p.video.height);
  checkEven(errors, "video.height", p.video.height);
  checkRequired(errors, "video.background", p.video.background);
  checkFont(errors, "layout", p.layout);
  checkPositive(errors, "layout.fontSize", p.layout.fontSize);
  checkPositive(errors, "layout.lineHeight", p.layout.lineHeight);
  if (p.layout.align !== undefined && p.layout.align !== "left" && p.layout.align !== "center") {
    errors.push({ field: "layout.align", message: `must be left or center, got: ${p.layout.align}` });
  }
  checkOptionalColor(errors, "layout.textColor", p.layout.textColor);
}

// A color that can be left out, for its default
function checkOptionalColor(errors: ValidationError[], field: string, color: string | undefined) {
  if (color !== undefined && color !== "" && !HEX_COLOR.test(color)) {
    errors.push({ field, message: `must be a #RRGGBB color, got: ${color}` });
  }
}

function checkColors(p: ProjectFile, errors: ValidationError[]) {
  p.colorSwatch.forEach((color, i) => {
    if (!HEX_COLOR.test(color)) {
      errors.push({ field: `colorSwatch[${i}]`, message: `must be a #RRGGBB color, got: ${color}` });
    }
  });
  if (p.tokens.some((t) => t.rhymeIndex !== null) && p.colorSwatch.length === 0) {
    errors.push({ field: "colorSwatch", message: "needs at least one color when words have rhyme groups" });
  }
}

export function validateForAnalyze(p: ProjectFile): ValidationError[] {
  const errors: ValidationError[] = [];
  checkAudio(p, errors);
  checkModel(p, errors);
  return errors;
}

export function validateForRhyme(p: ProjectFile): ValidationError[] {
  const errors: ValidationError[] = [];
  checkRequired(errors, "cmudict", p.cmudict);
  checkTokens(p, errors, true);
  return errors;
}

export function validateForExport(p: ProjectFile): ValidationError[] {
  const errors: ValidationError[] = [];
  checkVisuals(p, errors);
  checkAudio(p, errors);
  checkColors(p, errors);
  checkTokens(p, errors, true);
  return errors;
}

// A comma, which the engine joins to the word before it. It isn't highlighted
// with its rhyme group in the GUI.
export function isComma(token: Token): boolean {
  return token.text === ",";
}

// A rhyme group's color. Groups wrap around the swatch, as they do in the video.
export function groupColor(swatch: string[], group: number): string {
  return swatch.length > 0 ? swatch[group % swatch.length] : "#888888";
}

// Black or white, whichever reads better on a #RRGGBB background
export function textOn(hex: string): string {
  const value = parseInt(hex.slice(1), 16);
  const luminance = 0.299 * (value >> 16) + 0.587 * ((value >> 8) & 255) + 0.114 * (value & 255);
  return luminance > 140 ? "#000000" : "#ffffff";
}

export function formatTime(ms: number, precise = false): string {
  const clamped = Math.max(0, ms);
  const minutes = Math.floor(clamped / 60000);
  const seconds = Math.floor(clamped / 1000) % 60;
  const base = `${minutes}:${String(seconds).padStart(2, "0")}`;
  return precise ? `${base}.${String(Math.floor(clamped % 1000)).padStart(3, "0")}` : base;
}

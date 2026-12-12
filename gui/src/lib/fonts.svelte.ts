// The installed fonts and the faces inside font files, from the Rust backend.

import { invoke, isTauri } from "@tauri-apps/api/core";

export type FontFace = {
  name: string; // The full name, which a project stores as its font name
  family: string;
  style: string;
  path: string;
  lineScale: number; // How tall a line is, relative to the font size, as the video draws it
};

export type FontFamily = { family: string; faces: FontFace[] };

class Fonts {
  families = $state<FontFamily[]>([]);
  private filesRead = $state<Record<string, FontFace[]>>({});

  async load() {
    if (isTauri()) {
      this.families = await invoke<FontFamily[]>("list_fonts");
    }
  }

  // The file's faces, the standard one first. Throws a message if it isn't a font.
  async inspect(path: string): Promise<FontFace[]> {
    const faces = await invoke<FontFace[]>("inspect_font", { path });
    this.filesRead[path] = faces;
    return faces;
  }

  // Which face this name and file refer to, if the file has been read or is installed
  find(path: string, name: string): FontFace | undefined {
    const matches = (face: FontFace) => face.path === path && face.name.toLowerCase() === name.toLowerCase();
    return this.filesRead[path]?.find(matches) ?? this.families.flatMap((family) => family.faces).find(matches);
  }

  // The styles to offer alongside a face: its whole family if it's installed, or else its file's
  stylesWith(face: FontFace): FontFace[] {
    const installed = this.families.find((family) => family.faces.some((other) => other.path === face.path && other.name === face.name));
    return installed?.faces ?? this.filesRead[face.path] ?? [face];
  }
}

export const fonts = new Fonts();

export async function standardFont(): Promise<FontFace | null> {
  return isTauri() ? invoke<FontFace | null>("standard_font").catch(() => null) : null;
}

// Makes a font file drawable in the preview, under a name returned for CSS.
// Each file is only loaded once.
const previewFonts = new Map<string, Promise<string>>();
export function loadPreviewFont(path: string): Promise<string> {
  let loaded = previewFonts.get(path);
  if (!loaded) {
    const family = `rsans-preview-${previewFonts.size}`;
    loaded = invoke<ArrayBuffer>("read_font", { path })
      .then((data) => new FontFace(family, data).load())
      .then((face) => {
        document.fonts.add(face);
        return family;
      });
    loaded.catch(() => previewFonts.delete(path));
    previewFonts.set(path, loaded);
  }
  return loaded;
}

// The CSS font family that draws with a font: the chosen file, which may not
// be installed, or else the font's name. Call it while a component starts.
export function previewFamily(font: { fontName: string; fontPath: string } | undefined) {
  let loaded = $state<string | null>(null);
  $effect(() => {
    const path = font?.fontPath;
    loaded = null;
    if (path && isTauri()) {
      let stale = false;
      loadPreviewFont(path).then(
        (family) => {
          if (!stale) {
            loaded = family;
          }
        },
        () => {},
      );
      return () => {
        stale = true;
      };
    }
  });
  return {
    get family() {
      return [loaded, font?.fontName].filter(Boolean).map((name) => `"${name}"`).join(", ") || undefined;
    },
  };
}

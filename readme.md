<!-- Project Shields -->
![GitHub repo size][repo-size]
[![Engine][engine-svg]][engine-url]
[![GUI][gui-svg]][gui-url]
[![codecov][codecov-svg]][codecov-url]

<!-- Readme Text -->
# RSANS Lyric Alignment & Visualization Engine

## Overview
RSANS is an offline-first tool that turns a song into a time-synchronized lyric video. It transcribes the vocals with offline speech recognition ([whisper.cpp](https://github.com/ggml-org/whisper.cpp)) to get each word and its timing, groups rhyming words automatically using the [CMU Pronouncing Dictionary](https://github.com/cmusphinx/cmudict), and renders karaoke-style highlights with FFmpeg.

It can be used three ways:
- **Desktop app:** `rsans`, with a live preview of the video, editing of the words, their timing and their lines, and every step a click away. See [gui/README.md](gui/README.md) to build it.
- **Interactive terminal UI:** run `rsans-engine` in a terminal to fill in the settings, run each step with live progress, and preview the lyrics.
- **Command line:** subcommands that read and write a project file (`.rsans`, JSON inside), for scripts and automation.

The user guide for the desktop app is a documentation site in `docs/` (run `npm install && npm run dev` there to read it).

## Repository layout
- `engine/`: the C++ engine, `rsans-engine`, with its CMake build (`engine/CMakeLists.txt`), source (`engine/src/`) and tests (`engine/tests/`). It builds to `engine/build/`.
- `gui/`: the desktop app, `rsans` (see [gui/README.md](gui/README.md)), which runs the engine.
- `docs/`: the user guide, an [Astro Starlight](https://starlight.astro.build) site (see [docs/README.md](docs/README.md)).

## Features
- Offline audio processing (no cloud dependency)
- Accepts WAV, FLAC, OGG, Opus, MP3 and AIFF audio at any sample rate (AAC/M4A is not supported)
- Word-level timing via offline speech recognition
- Automatic rhyme detection, with rhyming words color-grouped
- Karaoke-style word highlighting, with lyrics that scroll when there are more lines than fit
- Colors for the lyrics, the title and artist, the header box and the background; lyrics left-aligned or centered
- Song playback in the lyrics view (play, pause, stop)
- Video export with burned-in visuals using FFmpeg
- Project checks before each step, listing every missing or invalid setting at once
- Interactive terminal UI: a start screen, live validation as you type, progress with cancelling and a log, and a lyrics view for correcting misheard words and rhyme groups
- Pickers for installed fonts and for Whisper models, with downloads of missing models; a file browser for every path
- Projects saved and loaded as `.rsans` files, with unsaved-changes prompts
- File-driven CLI workflow using the same project files, for scripting
- Desktop app:
  - A live preview of the video that follows the song, where the cover's border, the cover and the header's width are set by dragging
  - Editing of the words: correcting, adding and deleting them, moving them between lines, and setting rhyme groups by hand
  - Syncing words by hand from the playhead, with pinned anchors, and nudging their starts and ends
  - Undo and redo of every edit to the words, including transcribing and detecting rhymes
  - A warning before export for any line too wide for the video
  - Whisper models listed and downloaded into `engine/models/`

## Requirements

### To build
- CMake 3.28 or newer
- A C++17 compiler (GCC or Clang) and a C compiler
- pkg-config, git, and clang-tidy (run on the project's own code during the build)
- libass, libsndfile and fontconfig development packages
- Internet access when configuring: whisper.cpp, CLI11, nlohmann/json, dr_libs, stb, CMUdict, FTXUI, miniaudio, and GoogleTest are downloaded by CMake

On Ubuntu/Debian:
```sh
sudo apt-get install build-essential cmake git pkg-config clang-tidy libass-dev libsndfile1-dev libfontconfig-dev
```

### To run
- **FFmpeg** on your `PATH` (or pass `--ffmpeg /path/to/ffmpeg`). Used to convert audio for transcription and to render the video.
- **A Whisper model** in ggml format (`ggml-*.bin`). The build downloads `base.en` (about 142 MiB) to `engine/models/ggml-base.en.bin` the first time, and checks it against its published SHA-1. Configure with `-DRSANS_WHISPER_MODEL=base` (or another model's name) to download a different one, or with `-DRSANS_DOWNLOAD_WHISPER_MODEL=OFF` to skip it; it's always skipped in GitHub Actions. The interactive UI also lists whisper.cpp's models and can download them for you (see below). Or fetch one with whisper.cpp's download script, e.g. `base.en`:
  ```sh
  sh engine/build/_deps/whisper-src/models/download-ggml-model.sh base.en
  ```
- **The CMU Pronouncing Dictionary**, copied to `engine/cmudict/cmudict.dict` by the build.

Linux and macOS are supported. Windows is not.

## Installation
Build:
```sh
cmake -S engine -B engine/build
cmake --build engine/build
```

Install rsans-engine to ~/.local/bin (make sure this is on your PATH):
```sh
cmake --install engine/build --prefix ~/.local
```

## How to Use

### Interactive UI
Run `rsans-engine` with no arguments in a terminal:
```sh
rsans-engine
rsans-engine --ffmpeg /opt/ffmpeg/bin/ffmpeg   # with a specific ffmpeg binary
```

#### Start screen
It opens on a start screen with the RSANS title and four options:
- **New project:** a blank project with default settings: 1080x1920 video on white, standard text sizes and six rhyme colors. When `rsans-engine` is started from the repository folder (or `engine/`), the bundled `engine/cmudict/cmudict.dict` is filled in too.
- **Load project:** choose a project file (`.rsans`, or an older `.json` one) with the file browser. Its settings and any transcribed words are loaded; relative paths in it are read from the folder `rsans-engine` was started in, as on the command line.
- **Credits:** the libraries RSANS is built on.
- **Quit**

#### Editor
The editor has three tabs, with the project's file name and **Save**, **Save as** and **Menu** buttons at the top right:
- **Project:** every setting, grouped into Song, Audio, Video, Lyrics, Analysis and Colors, then a collapsed **Advanced settings** section (Enter opens it) with the FFmpeg path, the whisper.cpp folder and the pronouncing dictionary. Problems are checked as you type. A red `!` marks a field that needs attention: on its own it means the value is required, and any other problem (a missing file, a non-number) is written underneath. While Advanced settings is collapsed, a `!` beside its heading means one of them needs attention. Choosing an audio file shows its length.
- **Run:** buttons for **Analyze**, **Detect rhymes**, **Export...** and **Full run...**. Export and Full run first ask where to save the video, every time: the save dialog suggests the project's name with `.mp4` (e.g. `night-drive.mp4` for `night-drive.rsans`, or the song title before the project is saved), in the project's folder, or the folder you last saved this project's video to. `.mp4` is added if you leave out the extension, and replacing an existing video needs a second Enter. The subtitles are saved beside it as `.ass`. A step's button is dimmed until its settings are complete, and the Checks list shows what each step is still missing. While a step runs you get a progress bar, the current stage and a live log (collapsed at first; open it with **Log** below the checks), and **Cancel** stops it (a cancelled export deletes its partial video).
- **Lyrics:** the transcribed words, one row per line with its start time, with rhyming words shown in their rhyme color. Misheard words can be corrected here: move to a word with the arrow keys (the bar at the bottom shows it and when it's sung) and press Enter to edit it, or to **Delete word** for one that was never sung. Its timing is kept. To add a word that was missed, press **A** to add it after the highlighted word or **B** to add it before, on the same line. Its timing is fitted in from its neighbours: it fills the gap between them (up to a second, next to the word on its own line), or, with no gap, takes the second half of the word before it (the first half of the word after it, at the start of a line). Rhyme colors aren't updated by changing or adding a word, so the tab reminds you to run **Detect rhymes** again. The same dialog sets the word's **Rhyme group** by hand: **None**, any group in use (shown in its color, with the words already in it), or **New group**. Running Detect rhymes again replaces groups set by hand. Editing waits while a step is running, since the step replaces the words when it finishes.
  Below the words, **Play**/**Pause** and **Stop** play the project's audio file through your sound device, showing the time and a progress bar; **Space** plays and pauses from anywhere on the tab, and Down from the last line of words reaches the buttons. Stop, or the end of the song, goes back to the start. Choosing a different audio file, or leaving the project, stops it.

**Menu** (or Esc) goes back to the start screen. It waits while a step is running, since the step's results belong to the open project.

Pickers and the file browser open on top of the editor, with a yellow frame.

#### Saving
Press **Ctrl+S**, or **Save**, to save the project, including the transcribed words, as a `.rsans` file (JSON inside, the same format the command line uses). Projects can be saved at any point, even with settings still missing.
- A new project asks where to save it first, suggesting a name from the song title. After that, Ctrl+S saves straight to the same file.
- **Save as** saves a copy somewhere else. The name always gets the `.rsans` extension (`song.json` becomes `song.rsans`), and it asks before replacing a different file.
- A project loaded from an older `.json` file saves back to that file; use **Save as** to switch it to `.rsans`.
- The file name at the top shows `*` while there are unsaved changes. Quitting or going back to the start screen with unsaved changes asks whether to save first.

#### Choosing files
Every file path can be typed, or picked with its **Browse** button (move right from the path, or Tab to it). The file browser starts in the folder of the current path and lists folders plus the file types that setting accepts (images for the cover, audio files, and so on); tick **Show all files** to see everything. Type to filter the list, or type a path (`~` works) and press Enter to go straight to it. Enter opens a folder or chooses a file, Backspace with nothing typed goes up a folder, and Esc closes it. When saving (a project or a video) the typed text is the file name to save as.

#### Fonts
Fonts are chosen from the fonts installed on your system. Press Enter on **Header font** or **Lyrics font** to open the picker, type part of a name to filter the list, and press Enter to choose. Typing a path to a font file, or using **Browse files**, uses that file even if it isn't installed. Fonts are scanned in the background at startup, and the picker has a **Rescan fonts** button for fonts installed while it is running.

Font files can be anywhere, installed or not. When a video is exported, the two font files are copied into a temporary folder for that render and deleted when it ends, so nothing is copied until you export. The subtitles find a font by the name inside it, so if a font's name doesn't match its file (for example a name edited in the project file), the font row shows what the file's font is actually called, and the Run tab marks Export as "ready, but..." until you choose the font again.

#### Whisper models
Press Enter on **Whisper model** to choose from the models whisper.cpp offers. The list shows one model per size: tiny.en, base.en, small.en, medium.en, large-v3 and large-v3-turbo (RSANS transcribes English, so the English-only versions are offered), plus any you've already installed. Tick **Show all** for every variant, including the multilingual and quantized ones. **Other file...** picks any `.bin` model instead.

Installed models are marked ✓ and the rest show their download size, e.g. `medium.en (1.5 GiB)`; a `~` means the size is estimated. Choosing a model that isn't installed asks first, then downloads it with whisper.cpp's own `download-ggml-model.sh` (using curl or wget). The download runs on the Run tab with progress and can be cancelled; a failed or cancelled download leaves no partial file.

The models and their sizes are read from a whisper.cpp checkout (its `models/download-ggml-model.sh` and `models/README.md`), and models are stored in its `models/` folder, where that script puts them. By default that's the copy CMake downloads to build RSANS (`engine/build/_deps/whisper-src`). To use your own checkout, set it when configuring, or per run with an environment variable:
```sh
cmake -S engine -B engine/build -DRSANS_WHISPER_CPP_DIR=~/whisper.cpp
WHISPER_CPP_DIR=~/whisper.cpp rsans-engine
```
or type the folder into **whisper.cpp** under Advanced settings on the Project tab, which is remembered (see below).

#### Settings
The FFmpeg path and whisper.cpp folder belong to your computer rather than a project, so they aren't saved in the project file, even though they're under Advanced settings on the Project tab. Changing one there saves it to `~/.config/rsans/settings.json` (or `$XDG_CONFIG_HOME/rsans/settings.json`), and it's used every time RSANS starts. Only the settings you change are saved. `--ffmpeg` and `WHISPER_CPP_DIR` still win for the run they're given in, and aren't saved unless you then change that setting in Advanced settings. The pronouncing dictionary in the same section is remembered there too, once it points to a real file: new projects start with it (instead of the bundled `engine/cmudict/cmudict.dict`), and a loaded project that has none gets it filled in. It's also saved in each project, since the command line reads it from there. A missing or damaged settings file just means the defaults are used.

#### Keys
| Key | Action |
|---|---|
| Arrow keys / Tab | Move between tabs, fields and buttons |
| Enter | Press a button, open a picker, choose a font, model, file or folder, or edit the highlighted word |
| Backspace | In the file browser with nothing typed: go up a folder |
| Esc | Close the open dialog; in the editor with none open, go back to the start screen |
| Ctrl+S | Save the project |
| Ctrl+C | Quit (cancels a running step first; asks to save unsaved changes) |

### Command line
```sh
# Transcribe the audio into timed words
rsans-engine analyze -i project.rsans -o out.rsans

# Detect rhymes in the transcribed words
rsans-engine rhyme -i project.rsans -o out.rsans

# Export video based on project data
rsans-engine export -i project.rsans -o out.mp4

# Full run of analyze -> rhyme -> export
rsans-engine full -i project.rsans -o out.mp4

# Use a specific ffmpeg binary (works with any subcommand)
rsans-engine --ffmpeg /opt/ffmpeg/bin/ffmpeg full -i project.rsans -o out.mp4

# List what each step still needs, without running anything
rsans-engine validate -i project.rsans
```

Running `rsans-engine` with no subcommand prints the help when used in a script or pipe, instead of opening the interactive UI.

Each step checks that the project has what it needs before starting, and lists every problem if it doesn't:
```
Error: Project is not ready to run:
  model.path: file not found: models/ggml-base.en.bin
  cmudict: is required
```

`rsans-engine validate` exits with 0 if the project could be read, even if steps aren't ready, and 1 if it couldn't.

#### Stopping a step
`SIGTERM`, `SIGINT` (Ctrl+C) or `SIGHUP` stops a step cleanly: ffmpeg is stopped, temporary files, partial videos and their subtitles are deleted, no output project is written, and `rsans-engine` exits with code 130. A second signal ends it at once, for when it can't respond: a Whisper model can't be interrupted while loading, so the first signal takes effect once it has loaded. `SIGKILL` skips the cleanup.

The steps have no pause of their own, but `SIGSTOP` and `SIGCONT` pause and resume one. Send them to the whole process group, since ffmpeg shares it and `rsans-engine` won't pass them on. A paused process acts on `SIGTERM` only after `SIGCONT`.

| Exit code | Meaning |
|---|---|
| 0 | Finished |
| 1 | Failed, or the help was printed |
| 130 | Stopped by a signal, or because whatever was reading `--json` output went away |

#### Machine-readable output
`--json` (before the subcommand) reports on stdout for other programs to follow, one JSON object per line, flushed straight away. While a command runs, nothing else is written to stdout or stderr. It's for tools like the desktop app.
```sh
rsans-engine --json analyze -i project.rsans -o out.rsans
```
```json
{"event":"stage","stage":"transcribing","step":"analyze"}
{"event":"progress","fraction":0.14,"step":"analyze"}
{"event":"done","output":"out.rsans","step":"analyze"}
```

| `event` | Other fields | Meaning |
|---|---|---|
| `stage` | `step`, `stage` | A part of a step is starting |
| `progress` | `step`, `fraction` | How far through, from 0.0 to 1.0. Can repeat a value |
| `log` | `step`, `level`, `message` | A line from Whisper (`info`, `warn`, `error`) or ffmpeg (`info`) |
| `done` | `step`, `output` (if it wrote a file) | A step finished |
| `error` | `message`, `errors` | The command failed. `errors` lists `{field, message}` for each setting that stopped a step, and is empty for other failures |
| `cancelled` | | The step was stopped (see above) |
| `validation` | `steps` | From `validate`: for each of `analyze`, `rhyme`, `export` and `full`, `ready` and `errors` |

| `step` | Its stages, in order | Progress reported during |
|---|---|---|
| `analyze` | `converting-audio` (only if the audio needs it), `loading-model`, `transcribing` | `transcribing`: once per roughly 30 seconds of audio, so a short song may jump from 0 to 1 |
| `rhyme` | `detecting-rhymes` | At the end only |
| `export` | `building-subtitles`, `rendering` | `rendering`: every half second or so |

`full` reports the steps in turn. Progress restarts from 0 for each.

## Project File
A project is a `.rsans` file containing JSON. The interactive UI saves projects with this extension; the command line reads and writes any file name (older `.json` projects work everywhere). Every field shown below is required except `cmudict`, and `header.mediaHeight`, `header.mediaOffset`, `header.background`, `header.textColor`, `header.width`, `layout.align` and `layout.textColor` (not shown) are optional too, though a required path can be an empty string until a step needs it. A missing field or a wrong type stops the project being read, with an error saying where (`Invalid project file: (/header) key 'title' not found`). Fields RSANS doesn't know about are ignored, and aren't kept when it writes a project. A minimal one, before `analyze` has been run:
```json
{
    "header": {
        "title": "Song Title", "titleSize": 64,
        "artist": "Artist Name", "artistSize": 36,
        "fontName": "DejaVu Sans", "fontPath": "fonts/DejaVuSans.ttf",
        "media": "cover.png"
    },
    "audio": { "path": "song.mp3", "length": null },
    "video": { "width": 1080, "height": 1920, "background": "white" },
    "layout": {
        "fontName": "DejaVu Sans", "fontPath": "fonts/DejaVuSans.ttf",
        "fontSize": 48, "lineHeight": 60
    },
    "model": { "path": "models/ggml-base.en.bin" },
    "cmudict": "engine/cmudict/cmudict.dict",
    "colorSwatch": ["#FF8800", "#00AAFF", "#AA55FF"],
    "tokens": []
}
```

| Field | Notes |
|---|---|
| `header.title`, `header.artist` | Required, shown above the lyrics |
| `header.media` | Required cover image: PNG, JPEG, BMP, GIF or TGA (not video) |
| `header.mediaHeight` | Optional. Where the cover ends and the lyrics begin, in video pixels from the top: the cover is cut off there and the header sits on it. Leave it out, or set it to 0, for the cover's own height when it fills the width. The GUI sets it when you drag the border in the preview |
| `header.mediaOffset` | Optional. When the cover is taller than `header.mediaHeight`, how far it's moved up, in video pixels; never further than its bottom meeting the border. Leave it out, or set it to 0, to show its top. The GUI sets it when you drag the cover in the preview |
| `header.background` | Optional. The header box's `#RRGGBB` color. Leave it out for the default clay, `#D98B71` |
| `header.textColor` | Optional. The title's and artist's `#RRGGBB` color. Leave it out for black |
| `header.width` | Optional. The header box's width in video pixels; it stays centered and is never narrower than the title and artist. Leave it out, or set it to 0, to fit the text with 100 pixels either side. The GUI sets it when you drag the header's sides in the preview |
| `header.fontName`, `layout.fontName` | Required font family names, as the font itself names them (e.g. `DejaVu Sans`) |
| `header.fontPath`, `layout.fontPath` | Required font files, installed or not, in any folder |
| `audio.path` | Required. WAV, FLAC, OGG, Opus, MP3 or AIFF (the formats libsndfile reads). AAC/M4A is not supported; convert it first, e.g. `ffmpeg -i song.m4a song.flac` |
| `audio.length` | Seconds. Leave `null` to have it measured from the audio |
| `layout.align` | Optional. `left` or `center`: whether each line of lyrics starts at the left margin or is centered on the video. Leave it out for `left` |
| `layout.textColor` | Optional. The lyrics' `#RRGGBB` color. Leave it out for black. Rhyme highlights are drawn behind the words in their own colors |
| `video.width`, `video.height` | Required, positive, and even (required by the H.264 encoder) |
| `video.background` | Required. An FFmpeg color name or hex value |
| `model.path` | Whisper model, required by `analyze` |
| `cmudict` | Pronouncing dictionary, required by `rhyme` |
| `colorSwatch` | `#RRGGBB` colors for rhyme groups; at least one is needed once there are rhymes |
| `tokens` | The timed words. Filled in by `analyze`, rhyme groups added by `rhyme`, which replaces any groups they had |

What each step needs:
- **analyze:** `audio.path`, `model.path`
- **rhyme:** `cmudict`, and tokens from `analyze`
- **export:** the header, audio, video and layout settings, and tokens from `analyze`
- **full:** everything above, plus at least one color in `colorSwatch`

## Output Format
RSANS produces a rendered video file with time-synchronized lyric visualization burned into the frames.

Primary outputs:
- MP4 video containing the original audio and animated lyric overlays (karaoke-style word highlighting and rhyme-based color grouping)
- The ASS subtitle file used to render the lyrics, written next to the video with the same name (`out.mp4` → `out.ass`). Useful for checking timings.

Intermediate artifacts:
- Project files (`.rsans`, JSON) from `analyze` and `rhyme`, with the words, their timings, and rhyme group assignments

## Testing
All tests are built as part of the normal build

Run the full test suite:
```sh
cd engine/build
ctest --output-on-failure
```

(Optional) Run the test binary directly:
```sh
cd engine/build/tests
./test_rsans
```

Tests that run FFmpeg are skipped if `ffmpeg` is not on the `PATH`. The export tests and some font tests also skip if the DejaVu Sans font is not installed.

## Limitations
- English-only transcription
- Requires reasonably clean, clearly spoken or sung audio
- Lyrics come from the transcription. Words can be corrected, added and deleted in both UIs, and retimed and moved between lines in the desktop app, but not split or merged
- A line of lyrics wider than the video is cut off at its edge rather than wrapped (the desktop app warns about it before export)
- Audio with no detectable words (e.g. instrumentals) is rejected
- Word-level timing accuracy depends on the speech recognition model
- Does not handle overlapping vocals or polyphonic speech
- The video is rendered offline: the desktop app previews it, but the MP4 only exists once exported
- Text is drawn in the font file's own style: for bold or italic, choose the font's Bold or Italic file (it's never faked)
- Only one transcription can run at a time per process
- Downloading models from the UI needs internet access, `sh`, and curl or wget; everything else runs offline

<!-- CI Test Badges -->
[repo-size]:   https://img.shields.io/github/repo-size/dariustb/rsans
[engine-svg]:  https://github.com/dariustb/rsans/actions/workflows/engine.yml/badge.svg
[engine-url]:  https://github.com/dariustb/rsans/actions/workflows/engine.yml
[gui-svg]:     https://github.com/dariustb/rsans/actions/workflows/gui.yml/badge.svg
[gui-url]:     https://github.com/dariustb/rsans/actions/workflows/gui.yml
[codecov-svg]: https://codecov.io/gh/dariustb/rsans/graph/badge.svg
[codecov-url]: https://codecov.io/gh/dariustb/rsans

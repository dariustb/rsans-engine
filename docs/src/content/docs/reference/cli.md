---
title: Command line
description: Make lyric videos from a terminal or a script with rsans-engine.
---

Every step can be run from the command line with `rsans-engine`, using the same `.rsans` project files as the desktop app. Set a project up in the app, then render it, or many like it, from a script.

## Commands

```sh
# Transcribe the audio into timed words
rsans-engine analyze -i project.rsans -o out.rsans

# Detect rhymes in the transcribed words
rsans-engine rhyme -i project.rsans -o out.rsans

# Export the video
rsans-engine export -i project.rsans -o out.mp4

# All three in one go (the project isn't saved)
rsans-engine full -i project.rsans -o out.mp4

# List what each step still needs, without running anything
rsans-engine validate -i project.rsans
```

`-i` is the project to read and `-o` is where to write the result: a project for `analyze` and `rhyme`, a video for `export` and `full`. Exporting also saves the subtitles the video was rendered from beside it, as `out.ass`.

Add `--ffmpeg /path/to/ffmpeg` before the command to use a specific FFmpeg:

```sh
rsans-engine --ffmpeg /opt/ffmpeg/bin/ffmpeg export -i project.rsans -o out.mp4
```

## When something's missing

Each command checks the project before it starts, and lists everything that stops it at once:

```
Error: Project is not ready to run:
  model.path: file not found: models/ggml-base.en.bin
  cmudict: is required
```

`rsans-engine validate` shows the same list for every step, without running anything.

## Stopping

Press `Ctrl+C` to stop a step. It stops cleanly: nothing half-finished is left behind, so a stopped export deletes its partial video. Press `Ctrl+C` again to stop at once, if it doesn't respond (loading a large model can't be interrupted).

## Exit codes

| Code | Means |
|---|---|
| 0 | Finished |
| 1 | Failed, or the help was printed |
| 130 | Stopped |

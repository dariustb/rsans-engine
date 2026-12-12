---
title: Limitations
description: What RSANS doesn't do, or doesn't do yet.
---

## Transcription

- English only.
- Needs reasonably clean, clearly sung or spoken vocals. How well the words and their timing are heard depends on the [Whisper model](/guides/whisper-models/), and overlapping vocals aren't handled.
- A song with no words it can hear, such as an instrumental, can't be transcribed.

## Editing

- Words can be corrected, added, deleted, retimed and moved between lines, but not split or merged.
- Running **Detect rhymes** again replaces rhyme groups you've set by hand.
- There's no undo, so the app asks before changes that can't be taken back, such as resetting timings or removing all rhymes.

## The video

- Lyrics and the title and artist are always drawn in black, whatever the background color.
- A line of lyrics wider than the video is cut off at its edge rather than wrapped. Move some of its words to the next line.
- Text is drawn in the font's own style. For bold or italic, choose the font's Bold or Italic file.
- The preview shows the video as the song plays, but the MP4 file only exists once you export it.

## Files

- **Audio**: WAV, FLAC, OGG, Opus, MP3 or AIFF. AAC/M4A isn't supported; convert it first, for example `ffmpeg -i song.m4a song.flac`.
- **Cover**: a PNG, JPEG, BMP, GIF or TGA image; not a video.

## Systems

Linux and macOS only; not Windows.

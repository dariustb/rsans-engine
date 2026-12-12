---
title: Installation
description: What RSANS needs, and how to get it.
---

RSANS runs on **Linux** and **macOS**. Windows isn't supported.

## Getting RSANS

RSANS is currently built from its source code. The steps are in the [readme on GitHub](https://github.com/dariustb/rsans#installation); they build both the desktop app and the program it runs.

## What else you need

- **FFmpeg**, which RSANS uses to read audio and render videos. Install it with your system's package manager (for example `sudo apt install ffmpeg` on Ubuntu, or `brew install ffmpeg` on macOS). If it isn't on your `PATH`, set its location under **Advanced settings > FFmpeg** in the app.
- **A Whisper model**, the speech recognition model that hears the words. You can download one from inside the app; see [Whisper models](/guides/whisper-models/).
- **An internet connection**, only to download models. Everything else works offline.

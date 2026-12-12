---
title: The workspace
description: The desktop app's steps, video preview, projects and settings.
---

The desktop app walks a song through five steps, shown along the top of the window: **Project**, **Transcribe**, **Lyrics**, **Rhymes** and **Export**. Each one is marked when it's done or needs attention, and `Ctrl+1` to `Ctrl+5` jump between them.

## Running a step

Transcribing, detecting rhymes and exporting can take a while. While one runs you see what it's doing, a progress bar and a log, and you can **pause**, **resume** or **cancel** it. A cancelled export doesn't leave a half-finished video behind.

Each step lists anything it still needs before it can run, such as a missing audio file or model, so you know what to fill in.

## The video preview

The preview beside the steps shows the video as it will be exported: the cover, the header with the title and artist, and the lyrics in their font, size and spacing. It follows the song as it plays, so you see the lyrics scroll and light up. Turn it on or off with **View > Video Preview**.

You can change the layout by dragging in the preview:

- **The cover's border**: drag it up or down to set where the cover ends and the lyrics begin. It snaps a quarter of the way down the video.
- **The cover**: when it's taller than its space, drag it to choose which part shows.
- **The header's sides**: drag them to set its width. It stays centered, and never gets narrower than the title and artist.

## Playing the song

`Space` plays and pauses the song from anywhere outside a text field. The timeline shows the words along the song; zoom it with `Ctrl` and the scroll wheel, and press `Ctrl+0` to see the whole song again.

## Projects

Your work is saved as a `.rsans` project file, with every setting and every word.

- `Ctrl+S` saves; a new project asks where first. `Ctrl+Shift+S` saves a copy somewhere else.
- Closing a project or quitting with unsaved changes asks whether to save first.
- **File > Open Sample Project** opens a ready-made project to try things out.

## Settings

A few settings belong to your computer rather than to a project, so every project uses them. They're under **Advanced settings** on the Project step:

- **FFmpeg**: where FFmpeg is, if it isn't found on its own.
- **whisper.cpp folder**: where the list of downloadable models comes from. See [Whisper models](/guides/whisper-models/).
- **Pronouncing dictionary**: the dictionary used to find rhymes. Once it's set, new projects start with it.

---
title: Your first video
description: Make a lyric video with the desktop app, from start to finish.
---

This walks through one song with the desktop app. The steps are along the top of the window; `Ctrl+1` to `Ctrl+5` jump between them.

## 1. Project

**File > New Project** (`Ctrl+N`), then fill in the Project step:

- **Song**: the title, the artist, the audio file and the cover image, and the header's font, sizes and colors.
- **Transcription**: the Whisper model. `base.en` is a good start; if it isn't installed yet, choose it and press **Download**. A larger model is slower but hears more words correctly.
- **Video**: its width and height (1080 × 1920 to start) and background color.
- **Lyrics**: the font, its size and line height, whether lines are left-aligned or centered, and their color.
- **Rhyme colors**: one color per rhyme group, used in turn.

The video preview on the right shows the result as you go. You can drag the cover's border, move the cover inside it, and drag the sides of the header box.

## 2. Transcribe

Press **Transcribe**. RSANS loads the model and writes down every word with its timing, showing its progress as it goes. You can pause or cancel it.

## 3. Lyrics

Check the words while the song plays (`Space`). Select a word to fix it: press `Enter` to retype it, `Delete` to remove it, or `A` / `B` to add a missed word after or before it. If the timing is off, play the song and press `S` as each word is sung to pin it there. See [Editing lyrics and timing](/guides/lyrics/).

## 4. Rhymes

Press **Detect rhymes** to group rhyming words by color. You can move a word into another group, or out of every group, by hand.

## 5. Export

Choose where to save the video and press **Export**. If any line of lyrics is too wide for the video, the step warns you first, with a button to go and fix each one. The MP4 is written with the song, the cover and the lyrics burned in, and the subtitles it was rendered from are saved beside it as `.ass`. When it's done, a button opens the video.

Save the project (`Ctrl+S`) to come back to it later: the `.rsans` file keeps every setting and every word.

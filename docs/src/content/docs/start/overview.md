---
title: What is RSANS?
description: What RSANS does, and how a song becomes a lyric video.
---

RSANS turns a song into a karaoke-style lyric video, and it all runs offline on your own computer.

You give it a song, a cover image and some fonts. It listens to the song, writes down each word and when it's sung, and colors the words that rhyme with each other. Then it makes a video where the lyrics scroll under the cover and light up word by word as they're sung.

## How it works

A video takes three steps:

1. **Transcribe**: RSANS listens to the song and writes down every word with its timing.
2. **Detect rhymes**: words that rhyme are grouped, and each group gets its own color.
3. **Export**: the video is rendered as an MP4, with the song, the cover, the title and artist, and the lyrics.

Between the steps you can correct misheard words, fix their timing and change the rhyme groups, while a live preview shows the video as it will look.

Your work is saved as a **project** (a `.rsans` file), so you can come back to a song later.

## Ways to use it

Most people use the **desktop app**, `rsans`, which this guide covers. RSANS also has a [command line](/reference/cli/), for making videos from a script.

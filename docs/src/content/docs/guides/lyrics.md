---
title: Editing lyrics and timing
description: Correct misheard words, fix their timing, arrange the lines and set rhymes by hand.
---

Transcription is rarely perfect. On the **Lyrics** and **Rhymes** steps you can fix the words, their timing and the lines they're on. Select a word by clicking it or with the arrow keys.

Every change to the words can be undone with `Ctrl+Z` (or **Edit > Undo**) and redone with `Ctrl+Shift+Z`, including transcribing and detecting rhymes, so trying something out is safe. Typing into a word, or nudging the same edge again and again, undoes in one step.

## Words

| Key | Does |
|---|---|
| `Enter` | Edit the word's text |
| `Delete` | Delete the word, for one that was never sung |
| `A` / `B` | Add a word after / before the selected one, on the same line |

A new word's timing is fitted from its neighbours: it fills the gap between them (up to a second, next to the selected word), or, with no gap, takes the second half of the word before it (the first half of the word after it, at the start of a line).

Changing or adding words doesn't update the rhyme colors, so the Rhymes step is marked as needing attention until you run **Detect rhymes** again.

## Timing

### Syncing by hand

Play the song and press `S` as a word is sung: its start is set at the playhead and **pinned** there. Pinned words act as anchors:

- Words between two anchors are stretched to fit between them, keeping their spacing.
- Words after the last anchor move along with it. If that would push them past the end of the song, they share the time left evenly instead.
- Words before the first anchor are only pushed back where they'd overlap.

A start can't be set before the anchor behind it or after the one ahead of it; clear that anchor first. **Reset timings** spreads every word evenly across the song, keeping the words, lines and rhyme groups, for syncing from scratch.

### Nudging

| Key | Does |
|---|---|
| `[` / `]` | Move the word's start 50 ms earlier / later |
| `Shift+[` / `Shift+]` | Move its end 50 ms earlier / later |
| `Alt` with either | Move by 10 ms instead |

Words stay joined: moving a word's start also moves the end of the word before it, and pushing its end later moves the next word's start. Pulling an end earlier leaves a gap, which is kept until something runs into it. A nudge always leaves a neighbouring word at least 10 ms long.

## Lines

The video shows each line of lyrics as it's arranged here, so you can fix where lines break:

| Key | Does |
|---|---|
| `Alt+Up` / `Alt+Down` | Move the word to the line above / below |
| `Alt+Shift+Up` / `Alt+Shift+Down` | Put the word on a new line above / below |

Lines are runs of words in time order, so the words between the selected word and the line break move with it.

The video cuts off a line that's wider than it. The **Export** step lists any such lines, with how far over they are and a **Show** button that takes you to each one, so you can move some of its words to the next line.

## Rhymes

**Detect rhymes** groups the words by how they sound, and each group takes the next of the project's rhyme colors. Afterwards you can put a word in any group, start a new one, or take it out of every group. Running **Detect rhymes** again replaces groups you've set by hand, and **Remove all rhymes** clears them all, after asking.

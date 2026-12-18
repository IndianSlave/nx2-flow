# Movies

From 0.8.0, nx2-flow plays the movies on your SD card. They are in the **Media** section of a style: of the built-in styles,
**Front** has it.

## Watch one

1. Copy your movies to `/nx2-flow/movies/` on the SD card. Folders inside it are read too, one level down.
2. In nx2-flow, choose the style **Front**: press a stick in, or use **Settings > Look > Style**.
3. Touch or click the **Media** button, at the top. The movies show where the games were.
4. Press **A** on one.

**L** or **R**, or the **Games** button, goes back to the games.

Each movie shows a picture from its first minutes. They are made the first time the section opens, a second or so each, and kept
in `/nx2-flow/cache/movies/`. A movie's name is its file's name.

## Buttons

| Button | Does |
|---|---|
| A or + | Pause, play |
| Left, Right | 10 seconds back, on |
| Up, Down | A minute on, back |
| L, R (or ZL, ZR) | 5 minutes back, on |
| Y | From the start |
| X or - | What the file is: its video, its sound and its size |
| B | Back to the list |

A tap, or a click of the Joy-Con 2's pointer, shows the controls. Tap the line to jump there.

A movie goes on from where you left it. One left in its first 30 seconds or its last minute starts over.

## What it plays

| | |
|---|---|
| Files | `.mp4` and `.mkv`. A style can name others: see [Styles](Styles.md#media). |
| Tried on a console | H.264 at 1080p with AAC sound: picture and sound stay together. |
| Other video and sound | Most common kinds open (HEVC, VP9 and AV1 among them), but they weren't tried on a console. |
| Sound | Stereo. More channels are mixed down. With several languages in one file, it picks one: there is no choice yet. |
| Subtitles | Not shown. |
| HDR | Not converted: its colours look pale. |
| From a USB drive or a PC | No: from the SD card only. |

Movies are decoded by the console's processor, as the Switch 2's video decoder can't be reached from a homebrew program. 4K and
high bit rates may stutter: make a 1080p H.264 copy of those.

## In a style of your own

Add `"media": true` to its `style.json`, and a button with the action `media`. The folder and the kinds of file can be changed:
see [Styles > Media](Styles.md#media).

## If something goes wrong

| You see | Try |
|---|---|
| *This style has no Media section* | Choose the style **Front**. |
| *No movies in /nx2-flow/movies* | Check the folder, and that the files end in `.mp4` or `.mkv`. |
| *its video's codec isn't one this player has* | Make an H.264 copy of it. |
| It has no sound | Its sound is of a kind that can't be read: make a copy with AAC sound. |
| The picture stutters | Make a 1080p H.264 copy, at a lower bit rate. |

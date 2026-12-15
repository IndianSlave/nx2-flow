// SPDX-License-Identifier: GPL-2.0-or-later

// The menu's sounds: short effects as it is used (moving, choosing, going back...) and a style's music, mixed on a thread of
// their own and sent to the console's audio output (on a Switch 2, through aud:u). The menu's own effects are made here, from
// tones; a style can give its own, and music, as WAV files in its folder: 16-bit PCM or IMA ADPCM, mono or stereo, any rate
// (48000 Hz plays as it is, the rest is resampled). Nothing is required: without the output, everything is silent.
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>

namespace Sound {

/// The output and its thread. False, with `why`, when the console's audio output can't be had (the menu is then silent).
bool Start(std::string& why);
void Stop();

/// An effect, by name: move, focus, select, start, back, open, close, page, style, carry, drop, error, ask, toggle. One of the
/// style's own files when it has one by that name, else the menu's own.
void Effect(const std::string& name);

/// A style's own effects (name: a WAV file, as the C library takes its path), in place of the menu's; empty: the menu's.
/// What can't be read is left out, and said by Problems().
void UseEffects(const std::map<std::string, std::string>& files, float volume);

/// Music, from a WAV file streamed off the card (as the C library takes its path), at `volume` (0..1), from its start again at
/// its end when `loop`. The same file as now: it goes on as it is. Empty: none.
void Music(const std::string& file, float volume, bool loop);

/// The menu's own levels (its settings), 0..1: everything is played at these, times a style's own.
void Levels(float effects, float music);

/// A movie's sound (Media): stereo 16-bit frames at Rate(), queued as they are decoded and played after the rest, at full
/// volume. MovieRoom: how many more frames fit (two seconds are held at most). MovieFeed queues them (what doesn't fit is
/// left out). MovieClear empties the queue and counts from 0 again. MoviePlayed: frames played since. MoviePause: none
/// played (nor counted) while paused.
int Rate();
bool Running();
int MovieRoom();
void MovieFeed(const std::int16_t* frames, int count);
void MovieClear();
std::uint64_t MoviePlayed();
std::size_t MovieQueued();
void MoviePause(bool paused);

/// A banner's sound (a Wii disc's, a 3DS game's jingle), played while its banner is shown: stereo 16-bit frames at `rate`
/// (resampled to the output's), from `loop_from` again at its end (a frame; negative: once). The music is quieter meanwhile.
/// A new one takes the place of the one playing; StopJingle ends it (and Jingle with no frames).
void Jingle(const std::int16_t* frames, std::size_t count, int rate, long long loop_from, float volume);
void StopJingle();

/// What couldn't be played lately (a file that isn't a WAV this reads), for the style's log; emptied by reading it.
std::string Problems();

} // namespace Sound

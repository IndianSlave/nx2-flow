// SPDX-License-Identifier: GPL-2.0-or-later

// Movies (a style's Media section, style.json's "media"): the files of a folder of the card, a picture of each from its first
// minutes, and a player. Decoded on the CPU with FFmpeg (the Switch 2's video decoder is not reached from a homebrew program),
// on a thread of its own: its sound goes to the menu's audio output (Sound::Movie*), which is the clock its pictures follow.
// On the PC (the previews) nothing is decoded: made-up pictures stand in for a movie's.
#pragma once

#include <string>
#include <vector>

#include "ui_views.h"

namespace Media {

/// The movies of a folder of the card (and of its folders, one level down): their paths, by name. `extensions`: lower case,
/// without the dot (mp4, mkv).
std::vector<std::string> List(const std::string& folder, const std::vector<std::string>& extensions);

/// A movie's name: its file's, without its folder and its extension.
std::string Name(const std::string& path);

/// Pictures of movies, made on a thread of their own (paused while one plays) and kept in /nx2-flow/cache/movies/. Want asks
/// for them (the ones not yet made, in this order); Picture gives one once it is made (false until then, or when it can't be).
void Want(const std::vector<std::string>& paths);
bool Picture(const std::string& path, SwitchFrontend::Ui::Image& out);
/// Ends the pictures' thread (as the menu closes).
void StopPictures();

struct State {
    bool open{};
    bool paused{};
    bool ended{};
    bool sound{};       // (it has a sound the menu plays)
    bool waiting{};     // (no picture due yet: being read, or after a jump)
    double position{};  // seconds
    double duration{};  // seconds (0 not known)
    int w{}, h{};       // the pictures' size, as shown
    std::string error;  // (why it can't be played)
    std::string about;  // (what it is: its codecs, its size)
};

/// Opens a movie and starts playing it (from `from` seconds). False, with `why`, when it can't be read.
bool Open(const std::string& path, double from, std::string& why);
void Close();
void Pause(bool paused);
/// To that second (kept within the movie).
void Seek(double seconds);
State Look();
/// The picture due now, into `out` (its pixels replaced in place, for the GPU): true when it is a new one.
bool Frame(SwitchFrontend::Ui::Image& out);

} // namespace Media

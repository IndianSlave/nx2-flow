// SPDX-License-Identifier: GPL-2.0-or-later

// A 3DS game's file, as a plugin lists it (Toronja's games, say): its name, its icon, its 3D banner and its jingle, read from the
// file itself. A cartridge's dump (.3ds, .cci), a program (.cxi), an installable (.cia) or a homebrew (.3dsx), when what is read
// isn't encrypted: a decrypted dump, or a CIA whose content isn't. An encrypted one is listed by its file's name, with no icon.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "banner.h"
#include "library.h"

namespace Ctr {

/// Whether the file is one of a 3DS game's (by its ending).
bool IsCtrFile(const std::string& card_path);

struct Facts {
    std::string title, publisher;
    std::string code;      // its product code's last part ("XXXX" of CTR-P-XXXX), as GameTDB names it; empty: none
    std::uint64_t title_id{};
};

/// Its name and code, from its icon's file (SMDH) and its header. False when they can't be read (encrypted, or not a 3DS game).
bool ReadFacts(const std::string& card_path, Facts& out);
/// The same, of a file read through `read` (`at`, `to`, `size`: a USB drive's, a PC's).
bool ReadFactsBy(const std::function<bool(std::uint64_t, void*, std::size_t)>& read, Facts& out);

/// Its icon, 48 pixels a side (kept in `cache`, the game's folder, with its banner, the first time).
std::shared_ptr<Flow::AnimatedIcon> Icon(const std::string& card_path, const std::string& cache, std::string& why);

/// Its 3D banner, drawn by the CPU: `width` pixels wide, as wide as 5 is to 3 (the top screen's shape).
std::shared_ptr<Banner::Moving> BannerOf(const std::string& card_path, const std::string& cache, int width, std::string& why);

/// Its jingle: stereo 16-bit frames at `rate`; played once (loop_from -1).
bool Jingle(const std::string& card_path, const std::string& cache, std::vector<std::int16_t>& stereo, int& rate,
            long long& loop_from, std::string& why);

} // namespace Ctr

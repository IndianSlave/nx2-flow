// SPDX-License-Identifier: GPL-2.0-or-later

// A GameCube or Wii disc's banner (opening.bnr), read from the disc image: the picture a plugin's game shows when it has no
// cover. A Wii disc's: its channel's icon (meta/icon.bin: the pieces of its layout, BRLYT, drawn still as at its start); a
// GameCube disc's: its 96 by 32 banner.
//
// Read from the forms that keep a disc's files readable: a GameCube disc's ISO or GCM, and RVZ (zstd or none) and WIA (none)
// of either console. A Wii disc's ISO, WBFS or CISO keeps them encrypted, and its key isn't the menu's to have.

#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "library.h"

namespace Banner {

/// The icon, as its banner animates it (a GameCube disc's: still). `cache`: a folder of the card where what it needs of the
/// disc is kept once read (empty: read from the disc each time). Null and `why` when there is none.
std::shared_ptr<Flow::AnimatedIcon> DiscIcon(const std::string& card_path, const std::string& cache, std::string& why);

/// The icon at its start, in pixels as the menu's pictures are (0xAABBGGRR), `side` a side (the picture in the middle of the square).
/// False and `why` when the file has none, or it can't be read.
bool DiscIcon(const std::string& card_path, std::vector<std::uint32_t>& px, int& side, std::string& why);

} // namespace Banner

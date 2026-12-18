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

/// One piece of a frame of a banner, as the GPU draws it: a part of one of its pictures on four corners.
struct Piece {
    int texture{-1};  // (Moving::Texture's; -1: none, its colours alone)
    float xy[8]{};    // (its corners in the banner, 0 to 1 across and down: top left, top right, bottom left, bottom right)
    float st[8]{};    // (its picture's place at each)
    float colors[16]{}; // (each corner's colour, r g b a from 0 to 1, how see-through the piece is in its alpha)
    float black[4]{}, white[4]{1, 1, 1, 1}; // (its material's: a texel's colour is taken from black to white by it)
    int wrap_s{}, wrap_t{}; // (0 clamped, 1 repeated, 2 mirrored)
};

/// A picture that moves, of any shape: a Wii disc's banner.
struct Moving {
    virtual ~Moving() = default;
    /// How many frames it has (60 a second, as the Wii's); 0 when it is still.
    virtual int Frames() const = 0;
    /// Its width over its height.
    virtual float Aspect() const = 0;
    /// A frame, `w` by `h` pixels (0xAABBGGRR), drawn by the CPU: it takes its time (tens of milliseconds for a banner).
    virtual void DrawFrame(int frame, std::vector<std::uint32_t>& px, int& w, int& h) = 0;
    /// A frame as pieces for the GPU, back to front.
    virtual void Pieces(int frame, std::vector<Piece>& out) = 0;
    /// Its pictures, for Piece::texture.
    virtual int Textures() const = 0;
    virtual void Texture(int k, std::vector<std::uint32_t>& px, int& w, int& h) const = 0;
    /// Drawn by the CPU alone (DrawFrame), with no pieces for the GPU: a 3DS game's 3D banner.
    virtual bool Soft() const {
        return false;
    }
    /// A frame drawn here and now, before it returns (DrawFrame may give one drawn earlier): the computer's test times it.
    virtual void DrawNow(int frame, std::vector<std::uint32_t>& px, int& w, int& h) {
        DrawFrame(frame, px, w, h);
    }
};

/// A Wii disc's banner (its meta/banner.bin): the whole of its layout, as the Wii's menu shows it once its channel is chosen,
/// `width` pixels wide (its layout's own shape: 608 by 456, for a screen of 16:9 it is widened). `cache` as DiscIcon's.
/// Null and `why` when it has none (a GameCube disc has its icon only).
std::shared_ptr<Moving> DiscBanner(const std::string& card_path, const std::string& cache, int width, std::string& why);

/// A Wii disc's banner sound (its meta/sound.bin: BNS, the DSP's ADPCM; or a WAV or AIFF), as the Wii's menu plays it with the
/// banner: stereo 16-bit frames at `rate`, from `loop_from` again at its end (a frame; -1: once). False, and `why`, when it
/// has none. `cache` as DiscIcon's.
bool DiscSound(const std::string& card_path, const std::string& cache, std::vector<std::int16_t>& stereo, int& rate,
               long long& loop_from, std::string& why);

} // namespace Banner

// SPDX-License-Identifier: GPL-2.0-or-later

// Plugins, after WiiFlow's: another program on the card (an emulator, an app) whose games the shelf shows beside its own and
// starts by starting that program with the game named in its arguments.
//
// A plugin is a file of key=value lines in /nx2-flow/plugins/<id>.ini (docs/plugins.md):
//   name       = what the games are, shown in their "kind" and as their view's name
//   nro        = the program, a path of the card (/switch/<it>/<it>.nro)
//   folders    = folders of the card its games are in, "|" apart
//   folders_from = <a settings file of the program's>|<a key's start>: more folders, those named by that file's keys
//                that start so and end in a number (the program's own list of game folders)
//   extensions = the games' files' endings, "|" apart (no dots)
//   depth      = how many levels of folders inside those are looked into (0: none; 2 when not said)
//   arguments  = the program's arguments after its own path: {path} the game's file as the C library takes it ("sdmc:/..."),
//                {file} its name, {name} its name with no ending, {title} what the shelf calls it, {id} its code,
//                {nro} the program, {menu} this menu (for a program that can be told where to go back to)
//   read       = what a game's own file tells: "disc" (a GameCube or Wii disc's code and title: iso, gcm, wbfs, ciso, rvz,
//                wia) or "none" (its file's name only; when not said)
//   covers     = the GameTDB site its covers are under ("wii"), when its games have a code GameTDB knows
// A line "[...]" and lines with no "=" are skipped, as WiiFlow's "[PLUGIN]".

#pragma once

#include <string>
#include <vector>

#include "library.h"

namespace Plugins {

inline constexpr const char* kFolder = "/nx2-flow/plugins";

struct Plugin {
    std::string id;         // its file's name with no ending
    std::string name;
    std::string nro;        // a path of the card
    std::vector<std::string> folders;
    std::vector<std::string> extensions; // lower case, no dots
    int depth{2};
    std::string arguments;
    std::string read;       // "disc" or "none"
    std::string covers;     // a GameTDB site, or empty
    std::string error;      // why its games can't be started (its program isn't there); empty when they can
};

/// The plugins on the card, by id.
std::vector<Plugin> Load();

/// What a disc image's head tells (a GameCube or Wii disc, in one of the forms Dolphin reads): its code (6 characters, as
/// GameTDB files it), its title and which console it is for. False when the file isn't one, or its form keeps it hidden
/// (gcz: compressed from the start).
struct Disc {
    std::string code, title;
    bool wii{};
};
bool ReadDisc(const std::string& card_path, Disc& out);

/// A file's name made a title, as WiiFlow does: no ending, nothing from the first " (" or " [" on, "_" as spaces.
std::string TitleFromFile(const std::string& file);

/// The games of every plugin, as the shelf lists them (Game::Form::Plugin), by title.
std::vector<Flow::Game> Scan(const std::vector<Plugin>& plugins);

/// A plugin's arguments for one of its games, its placeholders filled. `menu` is this menu's NRO as the C library takes it.
std::string Arguments(const Plugin& plugin, const Flow::Game& game, const std::string& menu);

/// A plugin by id; null when there is none.
const Plugin* Find(const std::vector<Plugin>& plugins, const std::string& id);

} // namespace Plugins

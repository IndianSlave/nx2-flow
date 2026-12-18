// SPDX-License-Identifier: GPL-2.0-or-later

// Plugins, after WiiFlow's: another program on the card (an emulator, an app) whose games the shelf shows beside its own and
// starts by starting that program with the game named in its arguments.
//
// A plugin is a file of key=value lines in /nx2-flow/plugins/<id>.ini. docs/plugins.md tells every key; in short:
//
// What it is
//   name       = what the games are, shown in their "kind" and as their view's name
//   description, author, version, url = told of it in the menu (Settings > Views), nothing else
//   nro        = the program, a path of the card (/switch/<it>/<it>.nro)
//
// Where its games are, and what of them is shown
//   folders    = folders its games are in, "|" apart: of the card ("/x", "sdmc:/x"), of a USB drive ("usb:/x", or the
//                program's own name of one, its `usb`: "ums0:/x") or of a PC ("pc:/x", or its `pc`)
//   folders_from = <a settings file of the program's>|<a key's start>: more folders, those named by that file's keys
//                that start so and end in a number (the program's own list of game folders; a USB drive's or a PC's by
//                the program's own names of them)
//   extensions = the games' files' endings, "|" apart (no dots)
//   depth      = how many levels of folders inside those are looked into (0: none; 2 when not said)
//   read       = what a game's own file tells: "disc" (a GameCube or Wii disc's code and title: iso, gcm, wbfs, ciso, rvz,
//                wia) or "none" (its file's name only; when not said)
//   covers     = the GameTDB site its covers are under ("wii"), when its games have a code GameTDB knows
//   case       = the shape of its games' cases: switch, wii, gamecube, dvd, cd, square, or a width as a share of the height
//                (0.7); when not said, wii for covers = wii, else switch
//   icon       = what a game without a cover shows: banner (its disc's banner, as a Wii channel; read = disc), program
//                (the program's own icon) or none; banner when read = disc, else program
//   usb        = how the program names a USB drive's root, for games the menu finds on one ("ums0:"); empty: it can't read
//                one, and its games on a USB drive aren't listed (the menu says so)
//   pc         = the same for a PC's folders ("pc:"); empty: none
//
// How a game is started
//   arguments  = the program's arguments after its own path: {path} the game's file as the program takes it ("sdmc:/...",
//                or under `usb` or `pc`), {file} its name, {name} its name with no ending, {title} what the shelf calls it, {id}
//                its code, {nro} the program, {menu} this menu (for a program that can be told where to go back to), {pc} the
//                PC a game on a PC is on ("address:port"; empty for any other)
//   pc_arguments = arguments added after those for a game on a PC only, with the same placeholders ("--pc {pc}")
//   start      = sheet (A opens its Start page, with its options, as a game of the menu's own; when not said) or direct
//
// Options a game's Start page shows, each kept for that game only (its game.cfg) and given to the program as it starts
//   option.<key>.label   = what it is called (needed)
//   option.<key>.type    = choice (when not said), toggle, number or text
//   option.<key>.choices = <shown>=<written> | ...: a choice's (a toggle's: off and on, "Off=False | On=True" when not said)
//   option.<key>.min, .max, .step = a number's (step 1 when not said)
//   option.<key>.help    = told under it
//   option.<key>.group   = the heading it is listed under (its plugin's name when not said)
//   option.<key>.ini     = Section.Key: written into options_file, [Section] Key = value
//   option.<key>.argument = added to the arguments, {value} its value ("--fps {value}")
//   option.<key>.default = what it is when the game has none chosen; when not said, "Program's own": nothing written or added
//   option1, option2, ... = the short form: "<label> | <Section.Key> | <shown>=<written> | ...", a choice written to the file
//   options_file = where a game's options with .ini are written before it starts, as an INI file, a path of the card with
//                {id} and {name} as in arguments
//   options_base = a file of the program's own copied into that file first, when it is there (its own settings for the
//                game, kept: the options chosen go over them)
//   options_arguments = arguments added when that file is written: {options} the file
// A line "[...]" and lines with no "=" are skipped, as WiiFlow's "[PLUGIN]".

#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "library.h"
#include "nup.h"

namespace Plugins {

inline constexpr const char* kFolder = "/nx2-flow/plugins";

struct Plugin {
    std::string id;         // its file's name with no ending
    std::string name;
    std::string description, author, version, url;
    std::string nro;        // a path of the card
    std::string program;    // its program's own name (its NRO's), when it is there
    std::vector<std::string> nro_choices; // (every path its nro= names, "a.nro | b.nro": where its program may be)
    bool missing{};         // (its program is on the card at none of them: its view is passed over, and Views says so)
    std::vector<std::string> folders;     // (of the card)
    std::vector<std::string> usb_folders; // (of a USB drive, "/x": listed only by a view's reading, on its thread)
    std::vector<std::string> pc_folders;  // (of a PC, "/x": the same)
    std::vector<std::string> extensions; // lower case, no dots
    int depth{2};
    std::string arguments;
    std::string pc_arguments; // (added for a game on a PC)
    std::string read;       // "disc" or "none"
    std::string covers;     // a GameTDB site, or empty
    float case_aspect{};    // (its cases' width as a share of their height; 0: the menu's own)
    float case_depth{};     // (their thickness as a share of their height; 0: as thick as the menu's own)
    std::uint32_t case_color{}; // (their plastic, 0xAABBGGRR as the canvas takes it; 0: the menu's own)
    bool case_box{};            // (cardboard boxes, not cases: printed to their edges; case_kind = box, or the shape's own)
    std::string icon;       // banner, program or none
    std::string usb, pc;    // (how the program names a USB drive's root and a PC's; empty: it can't read them)
    bool direct{};          // (A starts a game at once, with no Start page)
    std::string layout;     // its view's layout when the user chose none: a style's id or name, its folder or zip, or a full path
    struct Option {
        std::string key;    // (game.cfg's "o:<key>")
        std::string label, help, group;
        std::string type{"choice"}; // choice, toggle, number, text
        std::vector<std::pair<std::string, std::string>> choices; // shown, written (a toggle's: off, on)
        double min{}, max{100}, step{1};
        std::string section, ini_key; // where it is written in the options file; empty: not there
        std::string argument;         // added to the arguments; empty: none
        std::string fallback;         // what it is when none is chosen; empty: the program's own (nothing given)
    };
    std::vector<Option> options;
    std::string options_file, options_base, options_arguments;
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
/// The same, of a file read through `read` (a USB drive's, a PC's).
bool ReadDiscBy(const Nup::ReadFn& read, Disc& out);

/// A file's name made a title, as WiiFlow does: no ending, nothing from the first " (" or " [" on, "_" as spaces.
std::string TitleFromFile(const std::string& file);

/// The games of every plugin, as the shelf lists them (Game::Form::Plugin), by title.
std::vector<Flow::Game> Scan(const std::vector<Plugin>& plugins);
/// One plugin's games in folders of the card (a view's own), `depth` levels down.
std::vector<Flow::Game> ScanFolders(const Plugin& plugin, const std::vector<std::string>& folders, int depth);

/// What a USB drive's or a PC's folder holds, as the menu reads one.
struct Entry {
    std::string name;
    bool folder{};
    std::uint64_t size{};
};
using ListFn = std::function<std::vector<Entry>(const std::string& path)>;
/// One plugin's games in folders of a USB drive (pc false) or of a PC ("/x"), `depth` levels down, read through `list` and,
/// for what a file tells of itself (read = disc or 3ds), `open` (nothing: by their files' names). Their paths are
/// "usb:/..." or "net:/..." (Game::Remote), a PC's games' net_host `host`. Nothing when the program can't read one
/// (CantRead). Stops when `cancel` is set.
std::vector<Flow::Game> ScanRemote(const Plugin& plugin, bool pc, const std::vector<std::string>& folders, int depth,
                                   const ListFn& list, const Nup::OpenFn& open, const std::string& host,
                                   const std::atomic<bool>* cancel = nullptr);
/// Why the plugin's games on a USB drive (pc false) or a PC aren't listed: its program can't be given one (no `usb` or
/// `pc` in its plugin). Empty when it can.
std::string CantRead(const Plugin& plugin, bool pc);

/// A game's file as its program takes it: "sdmc:/..." for the card's, under the plugin's `usb` or `pc` for a USB drive's or
/// a PC's.
std::string ProgramPath(const Plugin& plugin, const Flow::Game& game);

/// A plugin's arguments for one of its games, its placeholders filled (and pc_arguments for a game on a PC). `menu` is this
/// menu's NRO as the C library takes it.
std::string Arguments(const Plugin& plugin, const Flow::Game& game, const std::string& menu);

/// game.cfg's key for an option.
std::string OptionKey(const Plugin::Option& option);
/// An option's value for a game: what `chosen` (its game.cfg) has, else its default; empty: the program's own.
std::string OptionValue(const Plugin::Option& option, const Flow::Settings& chosen);
/// What an option's value is called on screen ("Program's own" for none).
std::string OptionShown(const Plugin::Option& option, const std::string& value);
/// The value after `value` (dir 1) or before it (dir -1), round: "Program's own" (empty) first.
std::string OptionNext(const Plugin::Option& option, const std::string& value, int dir);

/// A game's options as `chosen` (game.cfg's) given to its program: those with .ini written into the plugin's options file,
/// its own settings for the game copied in first; the arguments of those with .argument, and options_arguments when the file
/// was written. Empty when none is chosen (the program's own settings, untouched). `why` when the file couldn't be written.
std::string WriteOptions(const Plugin& plugin, const Flow::Game& game, const Flow::Settings& chosen, std::string& why);

/// A plugin by id; null when there is none.
const Plugin* Find(const std::vector<Plugin>& plugins, const std::string& id);
/// The menu's own case's real thickness as a share of its height (a plugin's case_depth is drawn in proportion to it).
float OwnCaseDepth();
/// The plastic of a console's case (a name of docs/plugins.md's table: "switch2"), 0xAABBGGRR; 0: the menu's own.
std::uint32_t CaseColor(const std::string& console);

} // namespace Plugins

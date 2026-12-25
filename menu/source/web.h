// SPDX-License-Identifier: GPL-2.0-or-later

// The menu's web manager: the card and the games run from a computer's or a phone's browser (any system), with nothing to
// install, while the menu is open. Settings, Transfer, Web manager; off unless turned on, with a password (menu.cfg's web,
// web_port, web_password). What it is for, beside the companion (a program for the computer, made for the card cold): what is
// only known on the console and the work of every day. Its pages (menu/web/, made into web_site.h by tools/embed_web.py):
//   Home      the menu's version, the card's room and kind, the games whose last run ended badly
//   Library   the games as the menu lists them; each game's settings (game.cfg), patches (exefs_patches, on and off, and
//             patches sent to it), logs (seen and taken), detailed log on or off, and save slots (taken as a .zip)
//   Send      NUP, NSP and XCI files dropped on the page, sent in pieces (a send cut short goes on from where it was), in parts
//             of 4,294,901,760 bytes on a FAT32 card
//   Files     the card's folders: listed, files taken (with ranges) and sent, folders made, renamed, deleted
//
// The server never touches the menu's own state. The menu gives it the list of its games (SetLibrary, after each scan) and the
// settings it knows (SetCfgOptions); what the server changes on the card it says back (TakeEvents), and the menu acts on it on its
// own thread: the library scanned again, a game's settings read again.
//
// How it is kept to its user: only addresses of a local network are answered; nothing but the login page without a session
// (a cookie, after the password); everything that changes something needs the header X-Nx2, which a page of another site can't
// send. It uses only the C library's sockets and files, so the same code runs on a computer (tools/web_test.cpp).

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Web {

inline constexpr int kDefaultPort = 8080;

struct Options {
    int port{kDefaultPort};
    std::string password;     // (never empty: the menu makes one up)
    std::string games_folder; // A path of the card: where games sent from the page go.
    std::string version;      // The menu's, said on the Home page.
    std::string log_file;     // Each login, change and error, as a C library path; empty: none.
    bool any_address{};       // (tools/web_test.cpp: addresses that aren't a local network's answered too)
};

struct State {
    bool running{};
    bool listening{};
    int port{};
    int clients{};                  // Connections open now.
    std::uint64_t received{}, sent{};
    std::string current;            // "Receiving /nx2-flow/games/x.nsp (1.2 GB of 4.1 GB)"
    std::vector<std::string> lines; // The last few things that happened.
};

/// A game as the menu lists it, for the Library page.
struct Game {
    std::string id;        // Its title id, 16 hex digits (its folder /nx2-flow/<id>).
    std::string title, version, note;
    std::string form;      // "NUP", "NSP", "XCI", "folder", "installed"
    std::string path;      // Of the card.
    std::uint64_t size{};
    std::string starts;    // "game loader", "LayeredFS"
};

/// A setting of game.cfg the menu knows, with the values it offers (empty values: any text).
struct CfgOption {
    std::string key, label, group, help;
    std::vector<std::string> values, shown;  // ("" first: the default, the key left out)
};

/// What the server changed, for the menu to act on (each taken once).
struct Events {
    bool rescan{};                         // Games were sent, renamed or deleted: the library scanned again.
    std::vector<std::string> cfg_changed;  // Title ids whose game.cfg (or patches, or debug) the page changed.
};

/// Listens on options.port from now on (until Stop), on a thread of its own. Nothing if it is already on.
void Start(const Options& options);
/// Hangs up every connection and stops listening.
void Stop();
/// What it is doing, for the screen.
State Look();

void SetLibrary(std::vector<Game> games);
void SetCfgOptions(std::vector<CfgOption> options);
Events TakeEvents();

} // namespace Web

// SPDX-License-Identifier: GPL-2.0-or-later

// Cover artwork for the shelf, after toronja's (src/citra_switch/covers.h).
//
// Files live in /nx2-flow/covers:
//   covers/full/<ID>.jpg|png   the whole wrap: back, spine and front (the shelf can turn it)
//   covers/<ID>.jpg|png        the front only
// where <ID> is the game's title id (16 hex digits) or the code GameTDB files the game under.
// A game has the title id and not that code, so the two are tied by a line of
//   covers/ids.txt             <title id>=<GameTDB code>
// which tools/fetch_covers.py writes on a PC, a game's settings (Covers, GameTDB code), or the console itself: when a game's
// code isn't known, its name is looked up in GameTDB's own list of games (downloaded once, kept as covers/gametdb-names.txt).
//
// They can be copied there by hand, fetched on a PC (tools/fetch_covers.py), or downloaded by the console itself when it has
// internet access.

#pragma once

#include <memory>
#include <string>
#include <vector>

#include "library.h"

namespace Covers {

struct Art {
    SwitchFrontend::Ui::Image image;
    bool full_wrap{};
};

/// How covers are downloaded (Settings, Covers; menu.cfg's cover_*).
struct Options {
    std::string region{"auto"}; // GameTDB's region tried first (US, EN, JA, KO, FR, DE, ES, IT, NL, PT, RU, AU, ZH); auto: by the code
    bool front_only{};          // the front alone, never the whole wrap
    bool match_names{true};     // a game with no code: looked up by its name in GameTDB's list
    // How large the pictures are asked for: 0 small (GameTDB's cover, coverfull), 1 medium (coverM, coverfullM), 2 large
    // (coverHQ, coverfullHQ); a size the site doesn't have, the next smaller. A Switch 1 has less memory: medium there.
#ifdef NX2FLOW_SWITCH1
    int quality{1};
#else
    int quality{2};
#endif
    // A game's own background for the styles that show one (SteamGridDB's "hero" pictures, as the companion takes them),
    // downloaded with its cover: only with a SteamGridDB key (steamgriddb.com, Preferences, API).
    bool backgrounds{true};
    std::string sgdb_key;
};
/// Quality's names, for Settings and menu.cfg.
inline const char* QualityName(int q) { return q <= 0 ? "low" : q == 1 ? "medium" : "high"; }
/// Where the styles look for a game's own background (each style's "images"); /nx2-flow/backgrounds when none is given.
void SetBackgroundFolders(const std::vector<std::string>& folders);
void SetOptions(const Options& options);
const Options& GetOptions();
/// GameTDB's regions, in the order Settings goes through them ("auto" first).
const std::vector<std::string>& Regions();

/// The cover for a game, or null. Decoding happens here, at most `budget` files per call
/// across all games (pass the same counter for a whole frame); a game over budget reports
/// null until a later frame.
std::shared_ptr<const Art> Get(const Flow::Game& game, int& budget);

/// Whether there is a cover file for this game at all (it may not be decoded yet).
bool HasFile(const Flow::Game& game);
/// The game's cover file as a path of the card (empty: none), and whether it is the whole wrap.
std::string FileOf(const Flow::Game& game, bool& wrap);

/// The code GameTDB files a game under, by covers/ids.txt (or a plugin's file); empty when nothing says.
std::string CodeFor(const Flow::Game& game);
/// Ties a game to a GameTDB code in covers/ids.txt (empty: the line taken out). False when the file couldn't be written.
bool SetCode(const Flow::Game& game, const std::string& code);

/// Creates the covers folders and a note saying what goes in them.
void EnsureFolders();

/// Forgets what is decoded, "this game has no cover" answers and ids.txt.
void Reset();

/// Downloads, in the background, the covers that are missing for these games (`force`: every one of them again, and GameTDB's
/// list of names read again). A game with no code is looked up by its name when Options says so. False when nothing was started
/// (no network here, nothing to fetch, or a download is already under way); Status() says which.
bool StartDownload(const std::vector<Flow::Game>& games, bool force = false);
bool Downloading();
/// Before the menu ends: a download still going is stopped after the file it is on, and waited for.
void Stop();
/// One line on the last or the running download; empty before the first.
std::string Status();
/// True once after a download that brought something: the shelf should look again.
bool TakeChanged();

/// (for the PC's tests) GameTDB's list of games (switchtdb.xml) made into the names file the lookup reads: "<code>\t<name>"
/// lines, the names as they are matched (NameKey). The number of games in it.
int NamesFromXml(const std::string& xml, const std::string& to_card_path);
/// A name as names are matched: its letters and digits, in lower case (accents, marks and spaces left out).
std::string NameKey(const std::string& name);
/// The codes of the games of that name in the names file, the likeliest first.
std::vector<std::string> CodesNamed(const std::string& names_card_path, const std::string& name);

} // namespace Covers

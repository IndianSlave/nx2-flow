// SPDX-License-Identifier: GPL-2.0-or-later

// The menu's web manager (source/web.cpp) on a computer, serving a folder in place of the card, to try its page in a browser:
//   g++ -std=gnu++20 -O2 -pthread -Isource -I../loader/runtime tools/web_test.cpp source/web.cpp source/library.cpp
//       source/nup.cpp source/images.cpp source/parts.cpp -o out/web_test
//   out/web_test <folder> [port] [password]     (Ctrl+C ends it; then http://127.0.0.1:<port>)
// Its games are the card's games folder's (menu.cfg's games, else /nx2-flow/games), scanned again as the page asks.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

#include "library.h"
#include "web.h"

static std::vector<Web::Game> Library(const std::string& folder) {
    std::vector<Web::Game> out;
    for (const Flow::Game& g : Flow::ScanGames(folder)) {
        if (!g.IsGame()) {
            continue;
        }
        Web::Game w;
        w.id = g.id, w.title = g.title, w.version = g.version, w.note = g.note, w.path = g.path, w.size = g.size;
        w.form = g.form == Flow::Game::Form::Nup ? "NUP" : g.form == Flow::Game::Form::Nsp ? (g.card_dump ? "XCI" : "NSP") : "folder";
        w.starts = "game loader";
        out.push_back(w);
    }
    return out;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("web_test <folder> [port] [password]\n");
        return 1;
    }
    Flow::SetCardRoot(argv[1]);
    std::string games = Flow::ReadSettings(Flow::kMenuCfg)["games"];
    if (games.empty()) {
        games = "/nx2-flow/games";
    }
    Web::Options o;
    o.port = argc > 2 ? std::atoi(argv[2]) : Web::kDefaultPort;
    o.password = argc > 3 ? argv[3] : "123456";
    o.games_folder = games;
    o.version = "test";
    Web::SetLibrary(Library(games));
    Web::SetCfgOptions({{"framerate", "Frame rate limit", "Performance", "The most frames a second.", {"", "unlocked", "30", "60"},
                         {"Game's own", "Unlocked", "30 fps", "60 fps"}},
                        {"overlay", "Overlay", "Overlay", "The game loader's overlay.", {"", "on", "off"}, {"As the game's kind says", "On", "Off"}},
                        {"memory", "Reported RAM (MB)", "Troubleshooting", "Override reported RAM.", {}, {}}});
    Web::Start(o);
    std::printf("http://127.0.0.1:%d  password %s  card %s  games %s\n", o.port, o.password.c_str(), argv[1], games.c_str());
    std::size_t shown = 0;
    while (true) {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        const Web::Events e = Web::TakeEvents();
        if (e.rescan) {
            Web::SetLibrary(Library(games));
        }
        for (const std::string& id : e.cfg_changed) {
            std::printf("(the menu would read %s's game.cfg again)\n", id.c_str());
        }
        const Web::State s = Web::Look();
        for (; shown < s.lines.size(); ++shown) {
            std::printf("%s\n", s.lines[shown].c_str());
        }
        if (s.lines.size() < shown) {
            shown = s.lines.size();
        }
        std::fflush(stdout);
    }
}

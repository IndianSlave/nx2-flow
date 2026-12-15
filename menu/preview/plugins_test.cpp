// SPDX-License-Identifier: GPL-2.0-or-later

// Plugins (source/plugins.cpp) on a pretend card: a plugin file, its folders (its own and its program's settings file's), disc
// images of each form with made-up codes and titles, and the arguments a game is started with.

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "library.h"
#include "plugins.h"

namespace fs = std::filesystem;

namespace {
int failures = 0;

void Check(bool ok, const std::string& what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    failures += ok ? 0 : 1;
}

void Put(const fs::path& path, const std::vector<std::uint8_t>& bytes) {
    fs::create_directories(path.parent_path());
    std::FILE* f = std::fopen(path.string().c_str(), "wb");
    std::fwrite(bytes.data(), 1, bytes.size(), f);
    std::fclose(f);
}

void PutText(const fs::path& path, const std::string& text) {
    Put(path, std::vector<std::uint8_t>(text.begin(), text.end()));
}

/// A disc's header: its code, its title, and the magic word of a Wii or a GameCube disc.
std::vector<std::uint8_t> Header(const char* code, const char* title, bool wii, bool magic = true) {
    std::vector<std::uint8_t> h(0x440, 0);
    std::memcpy(h.data(), code, 6);
    std::memcpy(h.data() + 0x20, title, std::strlen(title));
    if (magic) {
        const std::uint8_t w[4] = {0x5D, 0x1C, 0x9E, 0xA3}, g[4] = {0xC2, 0x33, 0x9F, 0x3D};
        std::memcpy(h.data() + (wii ? 0x18 : 0x1C), wii ? w : g, 4);
    }
    return h;
}

std::vector<std::uint8_t> At(std::size_t offset, const std::vector<std::uint8_t>& inner, std::size_t pad = 0x100) {
    std::vector<std::uint8_t> out(offset, 0);
    out.insert(out.end(), inner.begin(), inner.begin() + static_cast<long>(std::min(inner.size(), std::size_t{0x80})));
    out.resize(out.size() + pad, 0);
    return out;
}

const Flow::Game* ByFile(const std::vector<Flow::Game>& games, const std::string& file) {
    for (const Flow::Game& g : games) {
        if (g.file == file) {
            return &g;
        }
    }
    return nullptr;
}
} // namespace

int main() {
    const fs::path card = fs::temp_directory_path() / "nx2flow_plugins_test";
    fs::remove_all(card);
    fs::create_directories(card);
    Flow::SetCardRoot(card.string());

    PutText(card / "nx2-flow/plugins/dolphin.ini",
            "[PLUGIN]\n"
            "# a comment\n"
            "name = Dolphin\n"
            "nro = sdmc:/switch/dolphin/dolphin-nx2.nro\n"
            "folders = /games/wii | /games/gc/ | /games/wii\n"
            "folders_from = /switch/dolphin/launcher.ini|Library/Source\n"
            "extensions = iso|gcm|wbfs|ciso|rvz|.wia\n"
            "depth = 1\n"
            "arguments = --game \"{path}\" --by \"{menu}\"\n"
            "read = disc\n"
            "covers = wii\n");
    PutText(card / "nx2-flow/plugins/other.ini", "name = Other\nnro = /switch/other/other.nro\nfolders = /games/other\nextensions = bin\n");
    PutText(card / "switch/dolphin/dolphin-nx2.nro", "not really an nro");
    PutText(card / "switch/dolphin/launcher.ini",
            "# Dolphin NX SDL launcher\nLibrary/SourceCount = 3\nLibrary/Source0 = sdmc:/extra\nLibrary/Source1 = ums0:/wii\n"
            "Library/Source2UsbId = abc\nLibrary/Source2 = sdmc:/games/wii\n");

    Put(card / "games/wii/Plain Wii (USA).iso", Header("RAAE01", "A WII DISC", true));
    Put(card / "games/gc/sub/Cube_Disc [v1].gcm", Header("GAAP01", "A CUBE DISC", false));
    Put(card / "games/gc/sub/deeper/too deep.iso", Header("GBBE01", "TOO DEEP", false));
    {
        std::vector<std::uint8_t> wbfs = At(0x200, Header("RBBJ01", "A WBFS DISC", true));
        std::memcpy(wbfs.data(), "WBFS", 4);
        wbfs[8] = 9; // (sectors of 512 bytes)
        Put(card / "games/wii/b.wbfs", wbfs);
    }
    {
        std::vector<std::uint8_t> ciso = At(0x8000, Header("GCCE01", "A CISO DISC", false));
        std::memcpy(ciso.data(), "CISO", 4);
        Put(card / "games/wii/c.ciso", ciso);
    }
    {
        // (RVZ: the disc's kind says Wii, and its copy of the header has no magic word of its own here)
        std::vector<std::uint8_t> rvz = At(0x58, Header("RDDP01", "AN RVZ DISC", true, false));
        std::memcpy(rvz.data(), "RVZ\x01", 4);
        rvz[0x48 + 3] = 2;
        Put(card / "games/wii/d.rvz", rvz);
    }
    {
        std::vector<std::uint8_t> sjis = Header("GEEJ01", "x", false);
        sjis[0x20] = 0x82, sjis[0x21] = 0xA0; // (a Shift JIS title)
        Put(card / "extra/Japanese One (Japan).iso", sjis);
    }
    PutText(card / "games/wii/not a disc.iso", "just some text, long enough to be read as a header of 0x80 bytes......................................................");
    PutText(card / "games/wii/readme.txt", "x");
    Put(card / "games/wii/.hidden.iso", Header("RFFE01", "HIDDEN", true));

    const std::vector<Plugins::Plugin> plugins = Plugins::Load();
    Check(plugins.size() == 2, "two plugins");
    const Plugins::Plugin* d = Plugins::Find(plugins, "dolphin");
    Check(d && d->error.empty(), "dolphin's program is there");
    Check(d && d->nro == "/switch/dolphin/dolphin-nx2.nro", "its nro as a path of the card");
    Check(d && d->folders.size() == 3, "its folders: /games/wii, /games/gc and launcher.ini's sdmc:/extra (once each; the USB one left)");
    Check(d && d->extensions.size() == 6 && d->extensions.back() == "wia", "its extensions, the dot taken off");
    const Plugins::Plugin* o = Plugins::Find(plugins, "other");
    Check(o && !o->error.empty(), "the other plugin's program isn't there: " + (o ? o->error : std::string{}));

    const std::vector<Flow::Game> games = Plugins::Scan(plugins);
    for (const Flow::Game& g : games) {
        std::printf("     %-34s %-8s %-14s %s\n", g.path.c_str(), g.cover_code.c_str(), g.title.c_str(), g.note.c_str());
    }
    Check(games.size() == 7, "seven games (no text file, no hidden file, nothing two levels down)");
    const auto game = [&](const char* file) { return ByFile(games, file); };
    const Flow::Game* plain = game("Plain Wii (USA).iso");
    Check(plain && plain->cover_code == "RAAE01" && plain->title == "A WII DISC" && plain->note == "Dolphin - Wii", "a whole Wii disc");
    Check(plain && plain->form == Flow::Game::Form::Plugin && plain->plugin == "dolphin" && plain->cover_site == "wii", "a plugin's game");
    const Flow::Game* cube = game("Cube_Disc [v1].gcm");
    Check(cube && cube->cover_code == "GAAP01" && cube->note == "Dolphin - GameCube", "a GameCube disc one folder down");
    Check(game("b.wbfs") && game("b.wbfs")->cover_code == "RBBJ01", "a WBFS file");
    Check(game("c.ciso") && game("c.ciso")->cover_code == "GCCE01", "a CISO file");
    Check(game("d.rvz") && game("d.rvz")->cover_code == "RDDP01" && game("d.rvz")->note == "Dolphin - Wii", "an RVZ file, Wii by its kind");
    const Flow::Game* jp = game("Japanese One (Japan).iso");
    Check(jp && jp->cover_code == "GEEJ01" && jp->title == "Japanese One", "a Shift JIS title: its file's name instead");
    const Flow::Game* text = game("not a disc.iso");
    Check(text && text->cover_code.empty() && text->title == "not a disc" && text->cover_site.empty(), "not a disc: its file's name, no code");
    Check(Plugins::TitleFromFile("Some_Game (Europe) [b].rvz") == "Some Game", "a title from a file's name");

    if (plain && d) {
        const std::string args = Plugins::Arguments(*d, *plain, "sdmc:/switch/nx2-flow/nx2-flow.nro");
        std::printf("     arguments: %s\n", args.c_str());
        const std::string want_path = Flow::OnCard("/games/wii/Plain Wii (USA).iso");
        Check(args == "--game \"" + want_path + "\" --by \"sdmc:/switch/nx2-flow/nx2-flow.nro\"", "its arguments");
    }
    fs::remove_all(card);
    std::printf("%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}

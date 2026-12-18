// SPDX-License-Identifier: GPL-2.0-or-later

// Plugins (source/plugins.cpp) on a pretend card: a plugin file, its folders (its own and its program's settings file's), disc
// images of each form with made-up codes and titles, and the arguments a game is started with.

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "library.h"
#include "plugins.h"
#include "ctr.h"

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

// A pretend USB drive or PC: a folder of the PC this test runs on, listed and read as the menu reads one.
Plugins::ListFn ListOf(const fs::path& root) {
    return [root](const std::string& path) {
        std::vector<Plugins::Entry> out;
        std::error_code ec;
        for (const auto& e : fs::directory_iterator(root / path.substr(1), ec)) {
            out.push_back({e.path().filename().string(), e.is_directory(), e.is_directory() ? 0 : static_cast<std::uint64_t>(e.file_size())});
        }
        return out;
    };
}
Nup::OpenFn OpenOf(const fs::path& root, int* opened) {
    return [root, opened](const std::string& path, std::uint64_t& size) -> Nup::ReadFn {
        std::shared_ptr<std::FILE> f{std::fopen((root / path.substr(1)).string().c_str(), "rb"), [](std::FILE* x) {
                                         if (x) {
                                             std::fclose(x);
                                         }
                                     }};
        if (!f) {
            return {};
        }
        ++*opened;
        std::fseek(f.get(), 0, SEEK_END);
        size = static_cast<std::uint64_t>(std::ftell(f.get()));
        return [f](std::uint64_t at, void* to, std::size_t n) {
            return std::fseek(f.get(), static_cast<long>(at), SEEK_SET) == 0 && std::fread(to, 1, n, f.get()) == n;
        };
    };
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
            "folders = /games/wii | /games/gc/ | /games/wii | usb:/games/wii | pc:/gc/ | ums0:/wii | ums1:/x\n"
            "folders_from = /switch/dolphin/launcher.ini|Library/Source\n"
            "extensions = iso|gcm|wbfs|ciso|rvz|.wia\n"
            "depth = 1\n"
            "arguments = --game \"{path}\" --by \"{menu}\"\n"
            "read = disc\n"
            "covers = wii\n"
            "option1 = Renderer | Core.GFXBackend | Vulkan=Vulkan | OpenGL=OGL\n"
            "option2 = Resolution | Video_Settings.InternalResolution | Native=1 | 2x=2\n"
            "option3 = broken, no key | NoDot | A=1\n"
            "option4 = Widescreen | Video_Settings.wideScreenHack | Off=False | On=True\n"
            "options_file = /nx2-flow/plugins/dolphin/{id}.ini\n"
            "options_base = /switch/dolphin/GameSettings/{id}.ini\n"
            "options_arguments = --game-config \"{options}\"\n"
            "option.fps.label = Show frame rate\n"
            "option.fps.type = toggle\n"
            "option.fps.argument = --fps {value}\n"
            "option.fps.choices = Off=0 | On=1\n"
            "option.speed.type = number\n"
            "option.speed.label = Speed\n"
            "option.speed.min = 50\n"
            "option.speed.max = 200\n"
            "option.speed.step = 25\n"
            "option.speed.ini = Core.EmulationSpeed\n"
            "option.nowhere.label = Given in no way\n"
            "option.cpu.label = CPU\n"
            "option.cpu.choices = JIT=1 | Interpreter=0\n"
            "option.cpu.ini = Core.CPUCore\n"
            "option.cpu.default = 1\n"
            "case = cd\n"
            "usb = ums0:\n");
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
    Check(d && d->usb_folders == std::vector<std::string>{"/games/wii", "/wii"} && d->pc_folders == std::vector<std::string>{"/gc"},
          "its USB drive's folders (usb:, its program's ums0:, launcher.ini's once) and its PC's; another device's left");
    const Plugins::Plugin* o = Plugins::Find(plugins, "other");
    Check(o && !o->error.empty(), "the other plugin's program isn't there: " + (o ? o->error : std::string{}));
    Check(d && o && Plugins::CantRead(*d, false).empty() && !Plugins::CantRead(*d, true).empty() && !Plugins::CantRead(*o, false).empty(),
          "who can be given a USB drive's game, and why not: " + (o ? Plugins::CantRead(*o, false) : std::string{}));

    // (the games of a USB drive's folders, read where they are: a disc's header through what reads the drive)
    const fs::path drive = card / "pretend-usb";
    Put(drive / "games/wii/Remote Disc (USA).iso", Header("RXXE01", "A USB DISC", true));
    Put(drive / "games/wii/sub/Deeper.iso", Header("GYYE01", "", false));
    Put(drive / "games/wii/sub/two/Too Deep.iso", Header("GZZE01", "TOO DEEP", false));
    PutText(drive / "games/wii/readme.txt", "x");
    Put(drive / "games/wii/.hidden.iso", Header("RFFE01", "HIDDEN", true));
    if (d && o) {
        int opened = 0;
        const std::vector<Flow::Game> remote = Plugins::ScanRemote(*d, false, d->usb_folders, d->depth, ListOf(drive), OpenOf(drive, &opened), "");
        for (const Flow::Game& g : remote) {
            std::printf("     %-34s %-8s %-14s %s\n", g.path.c_str(), g.cover_code.c_str(), g.title.c_str(), g.note.c_str());
        }
        Check(remote.size() == 2 && opened == 2, "a USB drive's games: two, one folder down (no text, no hidden file, nothing deeper)");
        const Flow::Game* usb = ByFile(remote, "Remote Disc (USA).iso");
        Check(usb && usb->path == "usb:/games/wii/Remote Disc (USA).iso" && usb->Remote() && usb->cover_code == "RXXE01" &&
                  usb->title == "A USB DISC" && usb->note == "Dolphin - Wii, on the USB drive" && !usb->banner_icon && usb->size > 0,
              "a USB drive's game: its path, its disc's facts, its note");
        if (usb) {
            Check(Plugins::ProgramPath(*d, *usb) == "ums0:/games/wii/Remote Disc (USA).iso", "its path as its program names it");
            Check(Plugins::Arguments(*d, *usb, "m") == "--game \"ums0:/games/wii/Remote Disc (USA).iso\" --by \"m\"", "its arguments");
        }
        const Flow::Game* deeper = ByFile(remote, "Deeper.iso");
        Check(deeper && deeper->title == "Deeper" && deeper->cover_code == "GYYE01", "a disc with no title: its file's name");
        Check(Plugins::ScanRemote(*o, false, {"/"}, 3, ListOf(drive), OpenOf(drive, &opened), "").empty(),
              "a plugin with no usb = : nothing listed of a USB drive");
        Check(Plugins::ScanRemote(*d, true, d->pc_folders, d->depth, ListOf(drive), OpenOf(drive, &opened), "10.0.0.2").empty(),
              "nor of a PC with no pc =");
        std::atomic<bool> stop{true};
        Check(Plugins::ScanRemote(*d, false, d->usb_folders, d->depth, ListOf(drive), OpenOf(drive, &opened), "", &stop).empty(),
              "stopped: nothing read");
    }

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
    Check(text && text->cover_code.empty() && text->title == "not a disc" && text->cover_site == "wii",
          "not a disc: its file's name, no code (its site kept: looked up by its name)");
    Check(Plugins::TitleFromFile("Some_Game (Europe) [b].rvz") == "Some Game", "a title from a file's name");

    if (plain && d) {
        const std::string args = Plugins::Arguments(*d, *plain, "sdmc:/switch/nx2-flow/nx2-flow.nro");
        std::printf("     arguments: %s\n", args.c_str());
        const std::string want_path = Flow::OnCard("/games/wii/Plain Wii (USA).iso");
        Check(args == "--game \"" + want_path + "\" --by \"sdmc:/switch/nx2-flow/nx2-flow.nro\"", "its arguments");
    }
    for (const Plugins::Plugin::Option& o : d ? d->options : std::vector<Plugins::Plugin::Option>{}) {
        std::printf("     option %-28s %-7s [%s] %s  %s\n", o.key.c_str(), o.type.c_str(), o.section.c_str(), o.ini_key.c_str(),
                    o.argument.c_str());
    }
    Check(d && d->options.size() == 6, "six options (the short one with no Section.Key and the long one given in no way left out)");
    Check(d && d->options.size() == 6 && d->options[0].section == "Core" && d->options[0].ini_key == "GFXBackend" &&
              d->options[0].choices.size() == 2 && d->options[0].choices[1].second == "OGL",
          "an option's place and choices");
    Check(d && d->options.size() == 6 && d->options[3].key == "fps" && d->options[4].key == "speed" && d->options[5].key == "cpu",
          "the long ones after the short ones, in the file's order");
    Check(d && d->case_aspect > 1.1f && d->usb == "ums0:", "its case's shape and its USB drive's name");
    if (d && d->options.size() == 6) {
        const Plugins::Plugin::Option& speed = d->options[4];
        Check(Plugins::OptionNext(speed, "", 1) == "50" && Plugins::OptionNext(speed, "175", 1) == "200" &&
                  Plugins::OptionNext(speed, "200", 1).empty() && Plugins::OptionNext(speed, "", -1) == "200",
              "a number goes round from the program's own");
        const Plugins::Plugin::Option& fps = d->options[3];
        Check(Plugins::OptionNext(fps, "", 1) == "0" && Plugins::OptionShown(fps, "1") == "On" && Plugins::OptionShown(fps, "") == "Program's own",
              "a toggle's values and names");
        Check(Plugins::OptionValue(d->options[5], {}) == "1", "a default when none is chosen");
    }
    if (plain && d) {
        std::string why;
        Check(Plugins::WriteOptions(*d, *plain, {}, why) == " --game-config \"" + Flow::OnCard("/nx2-flow/plugins/dolphin/RAAE01.ini") + "\"" &&
                  why.empty(),
              "no option chosen: the one with a default given all the same");
        // (the program's own settings for the game, kept; a chosen one put in its section, another in a new section)
        PutText(card / "switch/dolphin/GameSettings/RAAE01.ini",
                "[Core]\r\nCPUThread = False\r\nGFXBackend = Vulkan\r\n\r\n[Controls]\r\nPadType0 = 6\r\n");
        const Flow::Settings chosen = {{"o:Core.GFXBackend", "OGL"}, {"o:Video_Settings.wideScreenHack", "True"}, {"o:fps", "1"},
                                       {"o:cpu", "0"}, {"other", "x"}};
        const std::string extra = Plugins::WriteOptions(*d, *plain, chosen, why);
        std::printf("     options: %s\n", extra.c_str());
        Check(why.empty(), "options written");
        Check(extra == " --game-config \"" + Flow::OnCard("/nx2-flow/plugins/dolphin/RAAE01.ini") + "\" --fps 1", "the options' arguments");
        std::FILE* f = std::fopen(Flow::OnCard("/nx2-flow/plugins/dolphin/RAAE01.ini").c_str(), "rb");
        std::string text;
        if (f) {
            char block[512];
            std::size_t n = 0;
            while ((n = std::fread(block, 1, sizeof block, f)) > 0) {
                text.append(block, n);
            }
            std::fclose(f);
        }
        std::printf("%s", text.c_str());
        Check(text == "[Core]\nCPUThread = False\nGFXBackend = OGL\nCPUCore = 0\n\n[Controls]\nPadType0 = 6\n[Video_Settings]\nwideScreenHack = True\n",
              "the program's own settings kept, the chosen ones over them");
    }
    // (the plugin docs/ gives for dolphin-nx: read whole, every option of its)
    if (fs::exists("../docs/plugins/dolphin.ini")) {
        fs::copy_file("../docs/plugins/dolphin.ini", card / "nx2-flow/plugins/dolphin.ini", fs::copy_options::overwrite_existing);
        const std::vector<Plugins::Plugin> shipped = Plugins::Load();
        const Plugins::Plugin* sd = Plugins::Find(shipped, "dolphin");
        std::printf("     shipped: %d options, icon %s, case %.3f\n", sd ? static_cast<int>(sd->options.size()) : -1, sd ? sd->icon.c_str() : "", sd ? sd->case_aspect : 0.0f);
        Check(sd && sd->options.size() == 10 && sd->icon == "banner" && sd->case_aspect > 0.7f && sd->options[0].group == "Graphics",
              "docs/plugins/dolphin.ini: its 10 options, its icon and its case");
        // (on a Switch 1's card: dolphin-nx's program there has another name)
        fs::rename(card / "switch/dolphin/dolphin-nx2.nro", card / "switch/dolphin/dolphin.nro");
        const std::vector<Plugins::Plugin> one = Plugins::Load();
        const Plugins::Plugin* s1 = Plugins::Find(one, "dolphin");
        Check(s1 && !s1->missing && s1->nro == "/switch/dolphin/dolphin.nro", "docs/plugins/dolphin.ini: the Switch 1's program");
        fs::rename(card / "switch/dolphin/dolphin.nro", card / "switch/dolphin/dolphin-nx2.nro");
    }
    // (a 3DS plugin, as docs/ gives Toronja's: its program found by its second name, its folders from config.ini's roms_dir and
    // roms_dir_2, and its games' facts read from the files)
    if (fs::exists("../docs/plugins/toronja.ini")) {
        fs::remove(card / "nx2-flow/plugins/dolphin.ini");
        fs::remove(card / "nx2-flow/plugins/other.ini");
        fs::copy_file("../docs/plugins/toronja.ini", card / "nx2-flow/plugins/toronja.ini", fs::copy_options::overwrite_existing);
        PutText(card / "switch/toronja.nro", "not really an nro");
        PutText(card / "switch/toronja/config/config.ini",
                "[Switch]\nroms_dir = sdmc:/switch/toronja/roms/\nroms_dir_2 = sdmc:/more3ds\nroms_dir_3 = ums0:/3ds\nroms_dir_4 = /bare\n");
        // A cartridge's dump: NCSD, its first partition an NCCH (not encrypted) whose ExeFS holds an SMDH.
        const auto ncsd = [](const char* product, std::uint64_t title_id, const char* title, bool crypted) {
            std::vector<std::uint8_t> f(0x4000 + 0x400 + 0x36C0, 0);
            std::memcpy(f.data() + 0x100, "NCSD", 4);
            f[0x120] = 0x20; // (partition 0 at 0x20 units: 0x4000)
            std::uint8_t* n = f.data() + 0x4000;
            std::memcpy(n + 0x100, "NCCH", 4);
            for (int k = 0; k < 8; ++k) {
                n[0x118 + k] = static_cast<std::uint8_t>(title_id >> (8 * k));
            }
            std::memcpy(n + 0x150, product, std::strlen(product));
            n[0x188 + 7] = crypted ? 0 : 0x4;
            n[0x1A0] = 1;    // (ExeFS at 1 unit: 0x200 in)
            n[0x1A4] = 0x1D; // (its size: 0x1D units, header and SMDH)
            std::uint8_t* e = n + 0x200;
            std::memcpy(e, "icon", 4);
            e[12] = 0xC0, e[13] = 0x36; // (0x36C0 bytes at 0)
            std::uint8_t* s = e + 0x200;
            std::memcpy(s, "SMDH", 4);
            for (std::size_t k = 0; title[k]; ++k) {
                s[8 + 0x200 + 0x80 + 2 * k] = static_cast<std::uint8_t>(title[k]); // (its English long name)
            }
            for (std::size_t k = 0; k < 5; ++k) {
                s[8 + 0x200 + 0x180 + 2 * k] = static_cast<std::uint8_t>("Maker"[k]); // (its publisher)
            }
            return f;
        };
        Put(card / "switch/toronja/roms/One Game (USA).3ds", ncsd("CTR-P-ABCE", 0x0004000000123400ull, "One: Game", false));
        Put(card / "more3ds/Locked.cci", ncsd("CTR-P-XYZE", 0x0004000000567800ull, "Locked", true));
        Put(card / "more3ds/An Update.3ds", ncsd("CTR-U-ABCE", 0x0004000E00123400ull, "Update", false));
        PutText(card / "more3ds/x.cia", "an installable: not listed by this plugin");
        const std::vector<Plugins::Plugin> shipped = Plugins::Load();
        const Plugins::Plugin* t = Plugins::Find(shipped, "toronja");
        Check(t && t->error.empty() && t->nro == "/switch/toronja.nro", "toronja: its Switch 1 name, the first on the card");
        for (const std::string& f : t ? t->folders : std::vector<std::string>{}) {
            std::printf("     toronja folder: %s\n", f.c_str());
        }
        Check(t && t->folders.size() == 3, "toronja: /switch/toronja/roms, roms_dir_2's /more3ds and roms_dir_4's /bare (roms_dir the same folder)");
        Check(t && t->usb_folders == std::vector<std::string>{"/3ds"} && t->pc_folders.empty(), "toronja: roms_dir_3's USB drive's /3ds");
        Check(t && t->read == "3ds" && t->icon == "banner" && t->case_aspect > 1.05f && t->case_aspect < 1.15f, "toronja: read 3ds, its icon, its case (wider than tall)");
        const std::vector<Flow::Game> found = t ? Plugins::ScanFolders(*t, t->folders, t->depth) : std::vector<Flow::Game>{};
        const auto named = [&](const std::string& file) -> const Flow::Game* {
            for (const Flow::Game& g : found) {
                if (g.file == file) {
                    return &g;
                }
            }
            return nullptr;
        };
        for (const Flow::Game& g : found) {
            std::printf("     found: %s | %s | %s\n", g.file.c_str(), g.title.c_str(), g.cover_code.c_str());
        }
        const Flow::Game* one = named("One Game (USA).3ds");
        Check(one && one->title == "One: Game" && one->publisher == "Maker" && one->cover_code == "ABCE" && one->cover_site == "3ds",
              "a 3DS game's name, publisher and code from its file");
        const Flow::Game* locked = named("Locked.cci");
        Check(locked && locked->title == "Locked" && locked->cover_code == "XYZE", "an encrypted one: its file's name, its code from the header");
        Check(!named("An Update.3ds") && !named("x.cia") && found.size() == 2, "no update, no CIA");
        if (t) {
            // (the same games on a USB drive and on a PC: read there, started with the program's names of them, the PC's address)
            const fs::path there = card / "pretend-pc";
            Put(there / "3ds/One Game (USA).3ds", ncsd("CTR-P-ABCE", 0x0004000000123400ull, "One: Game", false));
            Put(there / "3ds/An Update.3ds", ncsd("CTR-U-ABCE", 0x0004000E00123400ull, "Update", false));
            int opened = 0;
            const std::vector<Flow::Game> usb = Plugins::ScanRemote(*t, false, t->usb_folders, t->depth, ListOf(there), OpenOf(there, &opened), "");
            Check(usb.size() == 1 && usb[0].title == "One: Game" && usb[0].publisher == "Maker" && usb[0].cover_code == "ABCE" &&
                      usb[0].note == "Nintendo 3DS, on the USB drive",
                  "toronja on a USB drive: the game's facts read there, no update");
            const std::vector<Flow::Game> pc = Plugins::ScanRemote(*t, true, {"/3ds/"}, t->depth, ListOf(there), OpenOf(there, &opened), "192.168.1.20:28380");
            Check(pc.size() == 1 && pc[0].path == "net:/3ds/One Game (USA).3ds" && pc[0].net_host == "192.168.1.20:28380", "toronja on a PC");
            if (!usb.empty() && !pc.empty()) {
                const std::string a = Plugins::Arguments(*t, usb[0], "m"), b = Plugins::Arguments(*t, pc[0], "m");
                std::printf("     usb: %s\n     pc:  %s\n", a.c_str(), b.c_str());
                Check(a == "--game \"ums0:/3ds/One Game (USA).3ds\"", "toronja's arguments for a USB drive's game");
                Check(b == "--game \"pc:/3ds/One Game (USA).3ds\" --pc \"192.168.1.20:28380\"", "and for a PC's: its address too");
                Check(one && Plugins::Arguments(*t, *one, "m") == "--game \"" + Flow::OnCard(one->path) + "\"", "and for the card's: no --pc");
            }
        }
        if (one) {
            std::string why;
            Check(Ctr::Icon(one->path, "/cache/one", why) != nullptr, "its icon (" + why + ")");
            Check(fs::exists(card / "cache/one/ctr.cache"), "kept in its folder");
            Check(Ctr::BannerOf(one->path, "/cache/one", 400, why) == nullptr && !why.empty(), "no banner: why (" + why + ")");
        }
    }
    fs::remove_all(card);
    std::printf("%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}

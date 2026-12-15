// SPDX-License-Identifier: GPL-2.0-or-later

#include "plugins.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <set>
#include <sys/stat.h>

namespace Plugins {

namespace {

std::string Lower(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

std::string Trim(const std::string& s) {
    std::size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) {
        ++a;
    }
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) {
        --b;
    }
    return s.substr(a, b - a);
}

std::vector<std::string> Split(const std::string& s, char by) {
    std::vector<std::string> out;
    std::size_t at = 0;
    while (at <= s.size()) {
        const std::size_t next = s.find(by, at);
        const std::string piece = Trim(s.substr(at, next == std::string::npos ? std::string::npos : next - at));
        if (!piece.empty()) {
            out.push_back(piece);
        }
        if (next == std::string::npos) {
            break;
        }
        at = next + 1;
    }
    return out;
}

/// A path as the plugin wrote it ("sdmc:/x", "/x/", "x") as a path of the card ("/x").
std::string CardPath(std::string p) {
    if (p.rfind("sdmc:", 0) == 0) {
        p = p.substr(5);
    }
    if (p.empty() || p[0] != '/') {
        p = "/" + p;
    }
    while (p.size() > 1 && p.back() == '/') {
        p.pop_back();
    }
    return p;
}

void Replace(std::string& text, const std::string& what, const std::string& with) {
    for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + with.size())) {
        text.replace(at, what.size(), with);
    }
}

std::uint32_t Big32(const std::uint8_t* p) {
    return (std::uint32_t{p[0]} << 24) | (std::uint32_t{p[1]} << 16) | (std::uint32_t{p[2]} << 8) | p[3];
}

/// A disc's own header (its first 0x60 bytes, or more): its code, title and console. False when it isn't one.
bool FromHeader(const std::uint8_t* h, std::size_t size, bool wii_said, bool gc_said, Disc& out) {
    if (size < 0x60) {
        return false;
    }
    const bool wii = Big32(h + 0x18) == 0x5D1C9EA3u, gc = Big32(h + 0x1C) == 0xC2339F3Du;
    if (!wii && !gc && !wii_said && !gc_said) {
        return false;
    }
    std::string code;
    for (int k = 0; k < 6; ++k) {
        const char c = static_cast<char>(h[k]);
        if (!std::isalnum(static_cast<unsigned char>(c))) {
            return false;
        }
        code += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    std::string title;
    bool plain = true;
    for (std::size_t k = 0x20; k < std::min<std::size_t>(size, 0x60) && h[k] != 0; ++k) {
        plain = plain && h[k] >= 0x20 && h[k] < 0x7F; // (a Japanese disc's is Shift JIS: the file's name then)
        title += static_cast<char>(h[k]);
    }
    out.code = code;
    out.title = plain ? Trim(title) : std::string{};
    out.wii = wii || (wii_said && !gc);
    return true;
}

bool ReadAt(std::FILE* f, long at, std::uint8_t* to, std::size_t size) {
    return std::fseek(f, at, SEEK_SET) == 0 && std::fread(to, 1, size, f) == size;
}

} // namespace

bool ReadDisc(const std::string& card_path, Disc& out) {
    std::FILE* f = std::fopen(Flow::OnCard(card_path).c_str(), "rb");
    if (!f) {
        return false;
    }
    std::uint8_t head[0x80] = {};
    bool ok = false;
    if (ReadAt(f, 0, head, sizeof head)) {
        if (std::memcmp(head, "WBFS", 4) == 0) {
            // (WBFS: the disc's header is copied at the start of its first disc's entry, one of the drive's sectors in)
            const unsigned shift = head[8];
            std::uint8_t disc[0x80];
            ok = shift >= 9 && shift <= 16 && ReadAt(f, 1L << shift, disc, sizeof disc) && FromHeader(disc, sizeof disc, false, false, out);
        } else if (std::memcmp(head, "CISO", 4) == 0) {
            // (CISO: a map of 0x8000 bytes, then the blocks that are there; the first one always is)
            std::uint8_t disc[0x80];
            ok = ReadAt(f, 0x8000, disc, sizeof disc) && FromHeader(disc, sizeof disc, false, false, out);
        } else if ((std::memcmp(head, "WIA\x01", 4) == 0 || std::memcmp(head, "RVZ\x01", 4) == 0)) {
            // (WIA and RVZ: their second header, at 0x48, has the disc's kind (1 GameCube, 2 Wii) and its first 0x80 bytes)
            const std::uint32_t kind = Big32(head + 0x48);
            std::uint8_t disc[0x80];
            ok = ReadAt(f, 0x58, disc, sizeof disc) && FromHeader(disc, sizeof disc, kind == 2, kind == 1, out);
        } else {
            ok = FromHeader(head, sizeof head, false, false, out); // (a whole disc: iso, gcm)
        }
    }
    std::fclose(f);
    return ok;
}

std::string TitleFromFile(const std::string& file) {
    std::string name = file.substr(0, file.rfind('.'));
    for (const char* cut : {" (", " ["}) {
        if (const std::size_t at = name.find(cut); at != std::string::npos && at > 0) {
            name = name.substr(0, at);
        }
    }
    std::replace(name.begin(), name.end(), '_', ' ');
    name = Trim(name);
    return name.empty() ? file : name;
}

std::vector<Plugin> Load() {
    std::vector<Plugin> out;
    std::vector<std::string> files;
    Flow::ListFolders(kFolder, &files);
    for (const std::string& file : files) {
        if (file.size() < 5 || Lower(file.substr(file.size() - 4)) != ".ini" || file[0] == '.') {
            continue;
        }
        const Flow::Settings s = Flow::ReadSettings(std::string{kFolder} + "/" + file);
        const auto value = [&](const char* key) {
            const auto it = s.find(key);
            return it == s.end() ? std::string{} : it->second;
        };
        Plugin p;
        p.id = file.substr(0, file.size() - 4);
        p.name = value("name").empty() ? p.id : value("name");
        p.nro = value("nro").empty() ? std::string{} : CardPath(value("nro"));
        std::set<std::string> seen;
        for (const std::string& folder : Split(value("folders"), '|')) {
            if (seen.insert(Lower(CardPath(folder))).second) {
                p.folders.push_back(CardPath(folder));
            }
        }
        // (the program's own list of folders: the keys of its settings file that start so and end in a number)
        if (const std::vector<std::string> from = Split(value("folders_from"), '|'); from.size() == 2) {
            for (const auto& [key, path] : Flow::ReadSettings(CardPath(from[0]))) {
                if (key.size() <= from[1].size() || key.rfind(from[1], 0) != 0 ||
                    !std::all_of(key.begin() + static_cast<long>(from[1].size()), key.end(), [](char c) { return c >= '0' && c <= '9'; })) {
                    continue;
                }
                // (only folders of the card: a USB drive's, "ums0:/...", isn't the menu's to read here)
                if (path.rfind("sdmc:", 0) == 0 && seen.insert(Lower(CardPath(path))).second) {
                    p.folders.push_back(CardPath(path));
                }
            }
        }
        for (const std::string& e : Split(value("extensions"), '|')) {
            p.extensions.push_back(Lower(e[0] == '.' ? e.substr(1) : e));
        }
        if (const std::string d = value("depth"); !d.empty()) {
            p.depth = std::clamp(std::atoi(d.c_str()), 0, 6);
        }
        p.arguments = value("arguments");
        p.read = Lower(value("read"));
        p.covers = Lower(value("covers"));
        if (p.nro.empty()) {
            p.error = "Its plugin file names no program (nro=)";
        } else if (!Flow::Exists(p.nro)) {
            p.error = "Its program isn't on the SD card: " + p.nro;
        }
        out.push_back(std::move(p));
    }
    std::sort(out.begin(), out.end(), [](const Plugin& a, const Plugin& b) { return Lower(a.id) < Lower(b.id); });
    return out;
}

std::vector<Flow::Game> Scan(const std::vector<Plugin>& plugins) {
    std::vector<Flow::Game> out;
    for (const Plugin& p : plugins) {
        // (the program's own icon, shown for a game that has no cover)
        Flow::Game program;
        if (p.error.empty()) {
            Flow::NroFacts(p.nro, program);
        }
        std::set<std::string> listed;
        const auto look = [&](const auto& self, const std::string& folder, int depth) -> void {
            std::vector<std::string> files;
            const std::vector<std::string> folders = Flow::ListFolders(folder, &files);
            for (const std::string& file : files) {
                const std::size_t dot = file.rfind('.');
                if (file[0] == '.' || dot == std::string::npos ||
                    std::find(p.extensions.begin(), p.extensions.end(), Lower(file.substr(dot + 1))) == p.extensions.end()) {
                    continue;
                }
                Flow::Game g;
                g.form = Flow::Game::Form::Plugin;
                g.path = (folder == "/" ? std::string{} : folder) + "/" + file;
                if (!listed.insert(Lower(g.path)).second) {
                    continue;
                }
                g.file = file;
                g.plugin = p.id;
                g.launcher = p.nro;
                g.error = p.error;
                g.icon_at = program.icon_at;
                g.icon_bytes = program.icon_bytes;
                g.note = p.name;
                Disc disc;
                if (p.read == "disc" && ReadDisc(g.path, disc)) {
                    g.cover_code = disc.code;
                    g.title = disc.title;
                    g.note = p.name + " - " + (disc.wii ? "Wii" : "GameCube");
                }
                if (g.title.empty()) {
                    g.title = TitleFromFile(file);
                }
                g.cover_site = g.cover_code.empty() ? std::string{} : p.covers;
                struct stat st {};
                if (stat(Flow::OnCard(g.path).c_str(), &st) == 0) {
                    g.size = static_cast<std::uint64_t>(st.st_size);
                    g.mtime = static_cast<std::int64_t>(st.st_mtime);
                }
                out.push_back(std::move(g));
            }
            if (depth > 0) {
                for (const std::string& inner : folders) {
                    if (inner[0] != '.') {
                        self(self, (folder == "/" ? std::string{} : folder) + "/" + inner, depth - 1);
                    }
                }
            }
        };
        for (const std::string& folder : p.folders) {
            look(look, folder, p.depth);
        }
    }
    std::sort(out.begin(), out.end(), [](const Flow::Game& a, const Flow::Game& b) {
        const std::string x = Lower(a.title), y = Lower(b.title);
        return x != y ? x < y : a.path < b.path;
    });
    return out;
}

std::string Arguments(const Plugin& plugin, const Flow::Game& game, const std::string& menu) {
    // (an argument is cut at the spaces outside quotes: a value with a quote in it would end its argument early)
    const auto quoted = [](std::string s) {
        std::replace(s.begin(), s.end(), '"', '\'');
        return s;
    };
    std::string args = plugin.arguments;
    Replace(args, "{path}", quoted(Flow::OnCard(game.path)));
    Replace(args, "{file}", quoted(game.file));
    Replace(args, "{name}", quoted(game.file.substr(0, game.file.rfind('.'))));
    Replace(args, "{title}", quoted(game.title));
    Replace(args, "{id}", quoted(game.cover_code));
    Replace(args, "{nro}", quoted(Flow::OnCard(plugin.nro)));
    Replace(args, "{menu}", quoted(menu));
    return args;
}

const Plugin* Find(const std::vector<Plugin>& plugins, const std::string& id) {
    for (const Plugin& p : plugins) {
        if (p.id == id) {
            return &p;
        }
    }
    return nullptr;
}

} // namespace Plugins

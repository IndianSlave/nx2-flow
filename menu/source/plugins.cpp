// SPDX-License-Identifier: GPL-2.0-or-later

#include "plugins.h"
#include "ctr.h"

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

// The cases of other consoles' games, by their real measures (width, height and thickness in mm, the hinge on the left as
// every one of them has it) and their plastic's colour. A plugin names one (case = wii), or gives its measures (case = 135x190x14).
struct CaseShape {
    const char* names; // (its names, space apart, in lower case and with no spaces, hyphens or underscores of their own)
    float w, h, d;     // (mm)
    std::uint8_t r, g, b; // (its plastic; 0, 0, 0: the menu's own)
};
constexpr CaseShape kCaseShapes[] = {
    {"switch ns nx", 104, 170, 10, 0, 0, 0}, // (the menu's own)
    {"switch2 ns2", 104, 170, 10, 196, 46, 52}, // (the same shape, in its red)
    {"3ds n3ds 2ds", 122, 135, 12, 236, 236, 238},
    {"ds nds", 122, 135, 15, 34, 34, 38},
    {"wii", 135, 190, 14, 236, 236, 238},
    {"wiiu", 135, 190, 14, 38, 110, 190},
    {"gamecube gc ngc", 135, 190, 14, 30, 30, 34},
    {"ps1 psx playstation playstation1 cd jewel", 142, 125, 10, 64, 66, 72}, // (a jewel case: clear, over a black tray)
    {"ps2 playstation2", 135, 190, 14, 26, 26, 30},
    {"ps3 playstation3", 135, 171, 14, 204, 208, 214},
    {"ps4 playstation4", 135, 171, 13, 30, 82, 172},
    {"ps5 playstation5", 135, 171, 13, 36, 92, 190},
    {"psp", 104, 177, 14, 204, 208, 214},
    {"vita psvita", 105, 135, 12, 58, 108, 186},
    {"xbox", 135, 190, 14, 36, 120, 52},
    {"xbox360 x360", 135, 190, 14, 122, 190, 64},
    {"xboxone xone xboxseries xboxseriesx xboxseriess series", 135, 171, 12, 20, 128, 60},
    {"dvd", 135, 190, 14, 26, 26, 30},
    {"bluray bd", 135, 171.5f, 13, 36, 90, 180},
    {"square", 140, 140, 10, 0, 0, 0},
};
// (the menu's own case: what its thickness on the shelf is drawn as, in its real measures)
constexpr float kOwnCaseDepth = 10.0f / 170.0f;

/// A plugin's case= made into its shape: its width and thickness as shares of its height, and its colour (0: the menu's own).
/// Nothing for the menu's own case, or a value it doesn't understand.
void CaseOf(const std::string& said, float& aspect, float& depth, std::uint32_t& color) {
    aspect = depth = 0;
    color = 0;
    std::string name;
    for (const char c : said) {
        if (c != ' ' && c != '-' && c != '_') {
            name += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
    }
    if (name.empty()) {
        return;
    }
    for (const CaseShape& s : kCaseShapes) {
        std::string names = std::string{" "} + s.names + " ";
        if (names.find(" " + name + " ") == std::string::npos) {
            continue;
        }
        if (s.w == 104 && s.h == 170) {
            aspect = 0; // (the menu's own shape, as it draws it: its colour alone)
        } else {
            aspect = s.w / s.h;
            depth = s.d / s.h;
        }
        if (s.r || s.g || s.b) {
            color = 0xFF000000u | static_cast<std::uint32_t>(s.b) << 16 | static_cast<std::uint32_t>(s.g) << 8 | s.r;
        }
        return;
    }
    // (its own measures: 135x190x14, in mm; or 135x190, as thick as a DVD's; or the old width as a share of the height, 0.7)
    float w = 0, h = 0, d = 0;
    const char* text = name.c_str();
    char* end = nullptr;
    w = std::strtof(text, &end);
    if (end && *end == 'x') {
        h = std::strtof(end + 1, &end);
        if (end && *end == 'x') {
            d = std::strtof(end + 1, &end);
        }
        if (w > 0 && h > 0 && w <= 1000 && h <= 1000) {
            aspect = std::clamp(w / h, 0.2f, 3.0f);
            depth = d > 0 ? std::clamp(d / h, 0.01f, 0.5f) : 14.0f / 190.0f;
        }
        return;
    }
    if (end && *end == '\0') {
        aspect = std::clamp(w, 0.0f, 2.0f);
    }
}

}  // namespace

float OwnCaseDepth() {
    return kOwnCaseDepth;
}

namespace {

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
// A settings file's keys and values in its order; a key under an ini's "[Section]" also as "Section/key" (as a Qt settings
// file writes its keys itself: "Library/Source0").
std::vector<std::pair<std::string, std::string>> SectionedSettings(const std::string& card_path) {
    std::vector<std::pair<std::string, std::string>> out;
    std::FILE* f = std::fopen(Flow::OnCard(card_path).c_str(), "rb");
    if (!f) {
        return out;
    }
    std::string section;
    char line[1024];
    while (std::fgets(line, sizeof line, f)) {
        const std::string text = Trim(line);
        if (text.size() >= 2 && text.front() == '[' && text.back() == ']') {
            section = Trim(text.substr(1, text.size() - 2));
            continue;
        }
        const std::size_t eq = text.find('=');
        if (text.empty() || text[0] == '#' || text[0] == ';' || eq == std::string::npos) {
            continue;
        }
        const std::string key = Trim(text.substr(0, eq)), value = Trim(text.substr(eq + 1));
        out.emplace_back(key, value);
        if (!section.empty()) {
            out.emplace_back(section + "/" + key, value);
        }
    }
    std::fclose(f);
    return out;
}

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
        // (its program; several, "a.nro | b.nro": the first that is on the card, as one program is named on each console)
        for (const std::string& nro : Split(value("nro"), '|')) {
            const std::string at = CardPath(Trim(nro));
            if (p.nro.empty() || (!Flow::Exists(p.nro) && Flow::Exists(at))) {
                p.nro = at;
            }
        }
        std::set<std::string> seen;
        for (const std::string& folder : Split(value("folders"), '|')) {
            if (seen.insert(Lower(CardPath(folder))).second) {
                p.folders.push_back(CardPath(folder));
            }
        }
        // (the program's own list of folders: the keys of its settings file that start so and end in a number)
        if (const std::vector<std::string> from = Split(value("folders_from"), '|'); from.size() == 2) {
            for (const auto& [key, path] : SectionedSettings(CardPath(from[0]))) {
                // (the key itself, or it with a number after it, or "_" and a number: Source0, roms_dir_2)
                if (key.size() < from[1].size() || key.rfind(from[1], 0) != 0) {
                    continue;
                }
                std::string rest = key.substr(from[1].size());
                if (!rest.empty() && rest[0] == '_') {
                    rest.erase(0, 1);
                }
                if (!std::all_of(rest.begin(), rest.end(), [](char c) { return c >= '0' && c <= '9'; })) {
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
        p.description = value("description");
        p.author = value("author");
        p.version = value("version");
        p.url = value("url");
        p.usb = value("usb");
        p.pc = value("pc");
        p.direct = Lower(value("start")) == "direct";
        {
            std::string shape = Lower(value("case"));
            if (shape.empty()) {
                shape = p.covers == "wii" ? "wii" : p.covers == "3ds" ? "3ds" : "";
            }
            CaseOf(shape, p.case_aspect, p.case_depth, p.case_color);
            // (its plastic's colour, over the shape's own: #RRGGBB)
            if (const std::string color = value("case_color"); color.size() == 7 && color[0] == '#') {
                const unsigned long rgb = std::strtoul(color.c_str() + 1, nullptr, 16);
                p.case_color = 0xFF000000u | static_cast<std::uint32_t>((rgb >> 16) & 0xFF) | static_cast<std::uint32_t>(rgb & 0xFF00) |
                               static_cast<std::uint32_t>((rgb & 0xFF) << 16);
            }
        }
        p.icon = Lower(value("icon"));
        p.layout = value("layout");
        if (p.icon != "banner" && p.icon != "program" && p.icon != "none") {
            p.icon = p.read == "disc" || p.read == "3ds" ? "banner" : "program";
        }
        // (options, the short form: "option1 = <label> | <Section.Key> | <shown>=<written> | ...")
        const auto choices_of = [](const std::vector<std::string>& parts, std::size_t from) {
            std::vector<std::pair<std::string, std::string>> out;
            for (std::size_t c = from; c < parts.size(); ++c) {
                const std::size_t eq = parts[c].find('=');
                const std::string shown = Trim(eq == std::string::npos ? parts[c] : parts[c].substr(0, eq));
                const std::string written = Trim(eq == std::string::npos ? parts[c] : parts[c].substr(eq + 1));
                if (!shown.empty()) {
                    out.emplace_back(shown, written);
                }
            }
            return out;
        };
        for (int k = 1; k <= 60; ++k) {
            const std::vector<std::string> parts = Split(value(("option" + std::to_string(k)).c_str()), '|');
            const std::size_t dot = parts.size() >= 3 ? parts[1].find('.') : std::string::npos;
            if (dot == std::string::npos || dot == 0 || dot + 1 >= parts[1].size()) {
                continue; // (a label, Section.Key and a choice at least)
            }
            Plugin::Option o;
            o.key = parts[1];
            o.label = parts[0];
            o.section = parts[1].substr(0, dot);
            o.ini_key = parts[1].substr(dot + 1);
            o.choices = choices_of(parts, 2);
            if (!o.choices.empty()) {
                p.options.push_back(std::move(o));
            }
        }
        // (options, the long form: "option.<key>.<what> = ...", in the order their keys first come in the file)
        std::vector<std::string> keys;
        for (const auto& [name, v] : s) {
            if (name.rfind("option.", 0) != 0) {
                continue;
            }
            const std::size_t dot = name.find('.', 7);
            const std::string key = name.substr(7, dot == std::string::npos ? std::string::npos : dot - 7);
            if (!key.empty() && std::find(keys.begin(), keys.end(), key) == keys.end()) {
                keys.push_back(key);
            }
        }
        const std::vector<std::string> order = Flow::SettingsOrder(std::string{kFolder} + "/" + file);
        std::stable_sort(keys.begin(), keys.end(), [&](const std::string& x, const std::string& y) {
            const auto at = [&](const std::string& key) {
                for (std::size_t i = 0; i < order.size(); ++i) {
                    if (order[i].rfind("option." + key + ".", 0) == 0) {
                        return i;
                    }
                }
                return order.size();
            };
            return at(x) < at(y);
        });
        for (const std::string& key : keys) {
            const auto of = [&](const char* what) { return value(("option." + key + "." + what).c_str()); };
            Plugin::Option o;
            o.key = key;
            o.label = of("label");
            if (o.label.empty()) {
                continue;
            }
            o.type = Lower(of("type"));
            if (o.type != "toggle" && o.type != "number" && o.type != "text") {
                o.type = "choice";
            }
            o.help = of("help");
            o.group = of("group");
            o.argument = of("argument");
            o.fallback = of("default");
            if (const std::string ini = of("ini"); !ini.empty()) {
                const std::size_t dot = ini.find('.');
                if (dot != std::string::npos && dot > 0 && dot + 1 < ini.size()) {
                    o.section = Trim(ini.substr(0, dot));
                    o.ini_key = Trim(ini.substr(dot + 1));
                }
            }
            o.choices = choices_of(Split(of("choices"), '|'), 0);
            if (o.type == "toggle" && o.choices.size() != 2) {
                o.choices = {{"Off", "False"}, {"On", "True"}};
            }
            if (o.type == "number") {
                o.min = of("min").empty() ? 0 : std::atof(of("min").c_str());
                o.max = of("max").empty() ? 100 : std::atof(of("max").c_str());
                o.step = of("step").empty() ? 1 : std::atof(of("step").c_str());
                if (o.max < o.min) {
                    std::swap(o.min, o.max);
                }
                if (o.step <= 0) {
                    o.step = 1;
                }
            }
            if (o.type == "choice" && o.choices.empty()) {
                continue; // (a choice with nothing to choose)
            }
            if (o.section.empty() && o.argument.empty()) {
                continue; // (given to the program in no way)
            }
            p.options.push_back(std::move(o));
        }
        p.options_file = value("options_file");
        p.options_base = value("options_base");
        p.options_arguments = value("options_arguments");
        if (p.nro.empty()) {
            p.error = "Its plugin file names no program (nro=)";
        } else if (!Flow::Exists(p.nro)) {
            p.error = "Its program isn't on the SD card: " + p.nro;
        } else {
            Flow::Game program;
            if (Flow::NroFacts(p.nro, program)) {
                p.program = program.title;
            }
        }
        out.push_back(std::move(p));
    }
    std::sort(out.begin(), out.end(), [](const Plugin& a, const Plugin& b) { return Lower(a.id) < Lower(b.id); });
    return out;
}

std::vector<Flow::Game> ScanFolders(const Plugin& p, const std::vector<std::string>& folders, int depth) {
    std::vector<Flow::Game> out;
    // (the program's own icon, shown for a game that has no cover)
    Flow::Game program;
    if (p.error.empty() && p.icon != "none") {
        Flow::NroFacts(p.nro, program);
    }
    std::set<std::string> listed;
    const auto look = [&](const auto& self, const std::string& folder, int left) -> void {
        std::vector<std::string> files;
        const std::vector<std::string> inner_folders = Flow::ListFolders(folder, &files);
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
            Ctr::Facts ctr;
            if (p.read == "disc" && ReadDisc(g.path, disc)) {
                g.cover_code = disc.code;
                g.title = disc.title;
                g.note = p.name + " - " + (disc.wii ? "Wii" : "GameCube");
            } else if (p.read == "3ds" && Ctr::IsCtrFile(g.path) && Ctr::ReadFacts(g.path, ctr)) {
                // (a 3DS game's: its name and publisher from its icon's file, its code for its cover. An update's or a DLC's
                // CIA isn't a game to start: not listed)
                const std::uint32_t kind = static_cast<std::uint32_t>(ctr.title_id >> 32);
                if (kind == 0x0004000E || kind == 0x0004008C) {
                    continue;
                }
                g.cover_code = ctr.code;
                g.title = ctr.title;
                g.publisher = ctr.publisher;
            }
            if (g.title.empty()) {
                g.title = TitleFromFile(file);
            }
            g.cover_site = g.cover_code.empty() ? std::string{} : p.covers;
            g.banner_icon = p.icon == "banner";
            struct stat st {};
            if (stat(Flow::OnCard(g.path).c_str(), &st) == 0) {
                g.size = static_cast<std::uint64_t>(st.st_size);
                g.mtime = static_cast<std::int64_t>(st.st_mtime);
            }
            out.push_back(std::move(g));
        }
        if (left > 0) {
            for (const std::string& inner : inner_folders) {
                if (inner[0] != '.') {
                    self(self, (folder == "/" ? std::string{} : folder) + "/" + inner, left - 1);
                }
            }
        }
    };
    for (const std::string& folder : folders) {
        look(look, CardPath(folder), depth);
    }
    std::sort(out.begin(), out.end(), [](const Flow::Game& a, const Flow::Game& b) {
        const std::string x = Lower(a.title), y = Lower(b.title);
        return x != y ? x < y : a.path < b.path;
    });
    return out;
}

std::vector<Flow::Game> Scan(const std::vector<Plugin>& plugins) {
    std::vector<Flow::Game> out;
    for (const Plugin& p : plugins) {
        std::vector<Flow::Game> found = ScanFolders(p, p.folders, p.depth);
        out.insert(out.end(), std::make_move_iterator(found.begin()), std::make_move_iterator(found.end()));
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

std::string OptionKey(const Plugin::Option& option) {
    return "o:" + option.key;
}

std::string OptionValue(const Plugin::Option& option, const Flow::Settings& chosen) {
    if (const auto it = chosen.find(OptionKey(option)); it != chosen.end() && !it->second.empty()) {
        return it->second;
    }
    return option.fallback;
}

namespace {
std::string NumberText(double v) {
    char text[32];
    std::snprintf(text, sizeof text, "%.6g", v);
    return text;
}
} // namespace

std::string OptionShown(const Plugin::Option& option, const std::string& value) {
    if (value.empty()) {
        return "Program's own";
    }
    for (const auto& [shown, written] : option.choices) {
        if (written == value) {
            return shown;
        }
    }
    return value;
}

std::string OptionNext(const Plugin::Option& option, const std::string& value, int dir) {
    if (option.type == "text") {
        return value;
    }
    if (option.type == "number") {
        // (Program's own, then min, min + step... max, round)
        if (value.empty()) {
            return NumberText(dir > 0 ? option.min : option.max);
        }
        const double v = std::atof(value.c_str()) + (dir > 0 ? option.step : -option.step);
        if (v > option.max + option.step * 1e-6 || v < option.min - option.step * 1e-6) {
            return {};
        }
        return NumberText(std::clamp(v, option.min, option.max));
    }
    const int n = static_cast<int>(option.choices.size()) + 1;
    int at = 0;
    for (int c = 0; c + 1 < n; ++c) {
        if (option.choices[static_cast<std::size_t>(c)].second == value) {
            at = c + 1;
        }
    }
    at = (at + (dir < 0 ? n - 1 : 1)) % n;
    return at == 0 ? std::string{} : option.choices[static_cast<std::size_t>(at - 1)].second;
}

std::string WriteOptions(const Plugin& plugin, const Flow::Game& game, const Flow::Settings& chosen, std::string& why) {
    struct Set {
        std::string section, key, value;
    };
    std::vector<Set> sets;
    std::string extra; // (the arguments of the options given so)
    const auto quoted = [](std::string s) {
        std::replace(s.begin(), s.end(), '"', '\'');
        return s;
    };
    for (const Plugin::Option& o : plugin.options) {
        const std::string v = OptionValue(o, chosen);
        if (v.empty()) {
            continue;
        }
        if (!o.section.empty()) {
            sets.push_back({o.section, o.ini_key, v});
        }
        if (!o.argument.empty()) {
            std::string arg = o.argument;
            Replace(arg, "{value}", quoted(v));
            extra += " " + arg;
        }
    }
    if (sets.empty() || plugin.options_file.empty()) {
        if (!plugin.options_file.empty()) {
            // (nothing chosen now: a file left by an earlier start is taken away, so nothing reads its old options)
            std::string path = plugin.options_file;
            Replace(path, "{id}", game.cover_code.empty() ? game.file.substr(0, game.file.rfind('.')) : game.cover_code);
            Replace(path, "{name}", game.file.substr(0, game.file.rfind('.')));
            std::remove(Flow::OnCard(CardPath(path)).c_str());
        }
        return extra;
    }
    const auto fill = [&](std::string path) {
        Replace(path, "{id}", game.cover_code.empty() ? game.file.substr(0, game.file.rfind('.')) : game.cover_code);
        Replace(path, "{name}", game.file.substr(0, game.file.rfind('.')));
        return CardPath(path);
    };
    const std::string file = fill(plugin.options_file);
    // (the program's own settings for the game first, line by line: the options chosen are put in their sections over them)
    std::vector<std::string> lines;
    if (!plugin.options_base.empty()) {
        if (std::FILE* f = std::fopen(Flow::OnCard(fill(plugin.options_base)).c_str(), "rb")) {
            std::string text;
            char block[4096];
            std::size_t n = 0;
            while ((n = std::fread(block, 1, sizeof block, f)) > 0) {
                text.append(block, n);
            }
            std::fclose(f);
            std::size_t at = 0;
            while (at < text.size()) {
                std::size_t end = text.find('\n', at);
                std::string line = text.substr(at, end == std::string::npos ? std::string::npos : end - at);
                if (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }
                lines.push_back(std::move(line));
                if (end == std::string::npos) {
                    break;
                }
                at = end + 1;
            }
        }
    }
    for (const Set& s : sets) {
        const std::string header = "[" + s.section + "]";
        std::size_t start = lines.size();
        for (std::size_t k = 0; k < lines.size(); ++k) {
            if (Lower(Trim(lines[k])) == Lower(header)) {
                start = k;
                break;
            }
        }
        if (start == lines.size()) {
            lines.push_back(header);
        }
        std::size_t end = start + 1; // (the section's lines: up to the next section)
        while (end < lines.size() && Trim(lines[end]).rfind('[', 0) != 0) {
            ++end;
        }
        const std::string line = s.key + " = " + s.value;
        bool put = false;
        for (std::size_t k = start + 1; k < end; ++k) {
            const std::size_t eq = lines[k].find('=');
            if (eq != std::string::npos && Lower(Trim(lines[k].substr(0, eq))) == Lower(s.key)) {
                lines[k] = line;
                put = true;
            }
        }
        if (!put) {
            std::size_t at = end;
            while (at > start + 1 && Trim(lines[at - 1]).empty()) {
                --at; // (before the empty lines that end the section)
            }
            lines.insert(lines.begin() + static_cast<long>(at), line);
        }
    }
    Flow::MakeFolders(file.substr(0, file.rfind('/')));
    std::FILE* f = std::fopen(Flow::OnCard(file).c_str(), "wb");
    bool ok = f != nullptr;
    for (const std::string& line : lines) {
        ok = ok && std::fputs((line + "\n").c_str(), f) >= 0;
    }
    if (f) {
        ok = std::fclose(f) == 0 && ok;
    }
    if (!ok) {
        why = "Couldn't write " + file;
        return {};
    }
    std::string args = plugin.options_arguments;
    Replace(args, "{options}", quoted(Flow::OnCard(file)));
    return (args.empty() ? std::string{} : " " + args) + extra;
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

// SPDX-License-Identifier: GPL-2.0-or-later

// The menu's styles (style.h). style.json is read with QuickJS's own JSON.parse; layout.js runs in QuickJS too, with a budget
// of time a frame (a script that loops forever is stopped, and the menu goes back to the style it had).

#include "style.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "images.h"
#include "library.h"
#include "styles_builtin.h"

extern "C" {
#include "quickjs.h"

#include <sys/stat.h>
#if __has_include(<zlib.h>)
#include <zlib.h>
#define NX2_HAVE_ZLIB 1
#else
#define NX2_HAVE_ZLIB 0
#endif
}

namespace Flow {

using namespace SwitchFrontend::Ui;

namespace {

constexpr const char* kStyles = "/nx2-flow/styles";

std::string ReadText(const std::string& card_path) {
    std::string out;
    if (std::FILE* f = std::fopen(OnCard(card_path).c_str(), "rb")) {
        char block[4096];
        for (std::size_t n; (n = std::fread(block, 1, sizeof block, f)) > 0;) {
            out.append(block, n);
            if (out.size() > (1u << 20)) { // (a style's text is small: not a file to take in whole)
                break;
            }
        }
        std::fclose(f);
    }
    return out;
}

bool WriteText(const std::string& card_path, const std::string& text) {
    std::FILE* f = std::fopen(OnCard(card_path).c_str(), "wb");
    if (!f) {
        return false;
    }
    const bool ok = std::fwrite(text.data(), 1, text.size(), f) == text.size();
    return std::fclose(f) == 0 && ok;
}

// (the colours of the style being read, or of the one whose layout.js is run: "$name")
const std::map<std::string, u32>* g_palette = nullptr;

/// "#RRGGBB", "#RRGGBBAA", "#RGB" or [r, g, b, a] (0..255) as the canvas's colour, or "$name" (a colour of the style's palette:
/// "$name/AA" with its alpha AA, in hex); `fallback` otherwise.
u32 ParseColor(JSContext* ctx, JSValueConst v, u32 fallback) {
    if (JS_IsString(v)) {
        const char* s = JS_ToCString(ctx, v);
        u32 out = fallback;
        if (s && s[0] == '$') {
            std::string name = s + 1;
            unsigned long alpha = 0x100;
            if (const std::size_t slash = name.find('/'); slash != std::string::npos) {
                alpha = std::strtoul(name.c_str() + slash + 1, nullptr, 16);
                name.erase(slash);
            }
            if (g_palette) {
                if (const auto it = g_palette->find(name); it != g_palette->end()) {
                    out = it->second;
                    if (alpha <= 0xFF) {
                        out = (out & 0x00FFFFFFu) | static_cast<u32>(alpha) << 24;
                    }
                }
            }
        } else if (s && s[0] == '#') {
            const std::size_t n = std::strlen(s + 1);
            unsigned long value = std::strtoul(s + 1, nullptr, 16);
            if (n == 3) {
                const u32 r = (value >> 8) & 0xF, g = (value >> 4) & 0xF, b = value & 0xF;
                out = MakeColor(static_cast<u8>(r * 17), static_cast<u8>(g * 17), static_cast<u8>(b * 17));
            } else if (n == 6) {
                out = MakeColor(static_cast<u8>(value >> 16), static_cast<u8>(value >> 8), static_cast<u8>(value));
            } else if (n == 8) {
                out = MakeColor(static_cast<u8>(value >> 24), static_cast<u8>(value >> 16), static_cast<u8>(value >> 8),
                                static_cast<u8>(value));
            }
        }
        JS_FreeCString(ctx, s);
        return out;
    }
    if (JS_IsArray(v)) {
        int c[4] = {0, 0, 0, 255};
        for (uint32_t k = 0; k < 4; ++k) {
            JSValue e = JS_GetPropertyUint32(ctx, v, k);
            if (!JS_IsUndefined(e)) {
                int32_t n = 0;
                JS_ToInt32(ctx, &n, e);
                c[k] = std::clamp(n, 0, 255);
            }
            JS_FreeValue(ctx, e);
        }
        return MakeColor(static_cast<u8>(c[0]), static_cast<u8>(c[1]), static_cast<u8>(c[2]), static_cast<u8>(c[3]));
    }
    return fallback;
}

/// The values of an object, read with defaults.
struct Reader {
    JSContext* ctx;
    JSValueConst obj;

    JSValue Get(const char* key) const { return JS_GetPropertyStr(ctx, obj, key); }
    bool Has(const char* key) const {
        JSValue v = Get(key);
        const bool has = !JS_IsUndefined(v) && !JS_IsNull(v);
        JS_FreeValue(ctx, v);
        return has;
    }
    double Num(const char* key, double fallback) const {
        JSValue v = Get(key);
        double out = fallback;
        if (JS_IsNumber(v)) {
            JS_ToFloat64(ctx, &out, v);
        }
        JS_FreeValue(ctx, v);
        return out;
    }
    bool Bool(const char* key, bool fallback) const {
        JSValue v = Get(key);
        const bool out = JS_IsBool(v) ? JS_ToBool(ctx, v) != 0 : fallback;
        JS_FreeValue(ctx, v);
        return out;
    }
    std::string Str(const char* key, const std::string& fallback = {}) const {
        JSValue v = Get(key);
        std::string out = fallback;
        if (JS_IsString(v)) {
            const char* s = JS_ToCString(ctx, v);
            if (s) {
                out = s;
            }
            JS_FreeCString(ctx, s);
        }
        JS_FreeValue(ctx, v);
        return out;
    }
    u32 Color(const char* key, u32 fallback) const {
        JSValue v = Get(key);
        const u32 out = ParseColor(ctx, v, fallback);
        JS_FreeValue(ctx, v);
        return out;
    }
    /// A pair of numbers ([a, b]); false when it isn't one.
    bool Pair(const char* key, float& a, float& b) const {
        JSValue v = Get(key);
        bool ok = false;
        if (JS_IsArray(v)) {
            JSValue x = JS_GetPropertyUint32(ctx, v, 0), y = JS_GetPropertyUint32(ctx, v, 1);
            double dx = 0, dy = 0;
            ok = JS_IsNumber(x) && JS_IsNumber(y) && JS_ToFloat64(ctx, &dx, x) == 0 && JS_ToFloat64(ctx, &dy, y) == 0;
            if (ok) {
                a = static_cast<float>(dx);
                b = static_cast<float>(dy);
            }
            JS_FreeValue(ctx, x);
            JS_FreeValue(ctx, y);
        }
        JS_FreeValue(ctx, v);
        return ok;
    }
};

/// Where a gradient's edge is: a share of the screen (0..1), or "floor".
void ParseEdge(JSContext* ctx, JSValueConst obj, const char* key, float& value, bool& floor) {
    JSValue v = JS_GetPropertyStr(ctx, obj, key);
    if (JS_IsString(v)) {
        const char* s = JS_ToCString(ctx, v);
        floor = s && std::strcmp(s, "floor") == 0;
        JS_FreeCString(ctx, s);
    } else if (JS_IsNumber(v)) {
        double d = 0;
        JS_ToFloat64(ctx, &d, v);
        value = static_cast<float>(d);
        floor = false;
    }
    JS_FreeValue(ctx, v);
}

const char* const kColorRoles[] = {"background", "rail", "surface", "surfaceHi", "badge", "accent", "accentDim", "text", "textDim",
                                   "onAccent", "error", "hintBar", "line", "focus", "warnBg", "warnText", "wall", "horizon",
                                   "floorNear", "floorFar"};

u32* ColorRole(const std::string& role) {
    u32* const slots[] = {&kColBg, &kColRail, &kColSurface, &kColSurfaceHi, &kColBadge, &kColAccent, &kColAccentDim, &kColText,
                          &kColTextDim, &kColOnAccent, &kColError, &kColHintBar, &kColLine, &kColFocus, &kColWarnBg, &kColWarnText,
                          &kColShelfTop, &kColShelfHorizon, &kColFloorNear, &kColFloorFar};
    for (std::size_t k = 0; k < std::size(kColorRoles); ++k) {
        if (role == kColorRoles[k]) {
            return slots[k];
        }
    }
    return nullptr;
}

/// A box of a model (x, y, z its middle; w, h, d its size), its six faces as triangles; `label`: which face shows the game's
/// picture (front, back, top...; empty none).
void AddBox(Model& m, float x, float y, float z, float w, float h, float d, u32 color, const std::string& label) {
    const int part = m.tris.empty() ? 0 : std::max(0, m.tris.back().part + 1);
    const float x0 = x - w / 2, x1 = x + w / 2, y0 = y - h / 2, y1 = y + h / 2, z0 = z - d / 2, z1 = z + d / 2;
    // (each face's corners clockwise as seen from outside: TL, TR, BR, BL)
    const float faces[6][4][3] = {
        {{x0, y0, z0}, {x1, y0, z0}, {x1, y1, z0}, {x0, y1, z0}}, // front (towards the eye)
        {{x1, y0, z1}, {x0, y0, z1}, {x0, y1, z1}, {x1, y1, z1}}, // back
        {{x0, y0, z1}, {x0, y0, z0}, {x0, y1, z0}, {x0, y1, z1}}, // left
        {{x1, y0, z0}, {x1, y0, z1}, {x1, y1, z1}, {x1, y1, z0}}, // right
        {{x0, y0, z1}, {x1, y0, z1}, {x1, y0, z0}, {x0, y0, z0}}, // top
        {{x0, y1, z0}, {x1, y1, z0}, {x1, y1, z1}, {x0, y1, z1}}, // bottom
    };
    const char* names[6] = {"front", "back", "left", "right", "top", "bottom"};
    const float uv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    for (int f = 0; f < 6; ++f) {
        const bool is_label = label == names[f];
        const int idx[2][3] = {{0, 1, 2}, {0, 2, 3}};
        for (const auto& tri : idx) {
            ModelTri t;
            for (int i = 0; i < 3; ++i) {
                std::copy(faces[f][tri[i]], faces[f][tri[i]] + 3, t.p[i]);
                t.uv[i][0] = uv[tri[i]][0];
                t.uv[i][1] = uv[tri[i]][1];
            }
            t.color = color;
            t.label = is_label;
            t.part = part;
            m.tris.push_back(t);
        }
    }
}

/// An OBJ file (v, vt, f, usemtl) as a model: made 1 tall, its middle at 0, y turned to point down; a material named in
/// `materials` takes its colour, one named "label" (or given "label") shows the game's picture.
bool LoadObj(const std::string& card_path, const std::map<std::string, std::string>& materials, Model& m) {
    const std::string text = ReadText(card_path);
    if (text.empty()) {
        return false;
    }
    std::vector<std::array<float, 3>> v;
    std::vector<std::array<float, 2>> vt;
    std::string material;
    struct Face {
        std::vector<std::pair<int, int>> corners;
        std::string material;
    };
    std::vector<Face> faces;
    std::size_t at = 0;
    while (at < text.size()) {
        std::size_t end = text.find('\n', at);
        if (end == std::string::npos) {
            end = text.size();
        }
        const std::string line = text.substr(at, end - at);
        at = end + 1;
        if (line.rfind("v ", 0) == 0) {
            std::array<float, 3> p{};
            std::sscanf(line.c_str() + 2, "%f %f %f", &p[0], &p[1], &p[2]);
            v.push_back(p);
        } else if (line.rfind("vt ", 0) == 0) {
            std::array<float, 2> t{};
            std::sscanf(line.c_str() + 3, "%f %f", &t[0], &t[1]);
            vt.push_back(t);
        } else if (line.rfind("usemtl ", 0) == 0) {
            material = line.substr(7);
            while (!material.empty() && (material.back() == '\r' || material.back() == ' ')) {
                material.pop_back();
            }
        } else if (line.rfind("f ", 0) == 0) {
            Face f;
            f.material = material;
            std::size_t p = 2;
            while (p < line.size()) {
                while (p < line.size() && line[p] == ' ') {
                    ++p;
                }
                if (p >= line.size() || line[p] == '\r') {
                    break;
                }
                int vi = 0, ti = 0;
                vi = std::atoi(line.c_str() + p);
                const std::size_t slash = line.find('/', p), space = line.find(' ', p);
                if (slash != std::string::npos && (space == std::string::npos || slash < space)) {
                    ti = std::atoi(line.c_str() + slash + 1);
                }
                f.corners.push_back({vi, ti});
                p = space == std::string::npos ? line.size() : space;
            }
            if (f.corners.size() >= 3 && f.corners.size() <= 64) {
                faces.push_back(std::move(f));
            }
        }
        if (faces.size() > 20000) {
            break; // (a model of a game on a shelf: a few thousand triangles at most)
        }
    }
    if (v.empty() || faces.empty()) {
        return false;
    }
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
    for (const auto& p : v) {
        for (int i = 0; i < 3; ++i) {
            lo[i] = std::min(lo[i], p[i]), hi[i] = std::max(hi[i], p[i]);
        }
    }
    const float tall = std::max(1e-6f, hi[1] - lo[1]);
    const float mid[3] = {(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, (lo[2] + hi[2]) / 2};
    const auto vertex = [&](int i) {
        const int k = i < 0 ? static_cast<int>(v.size()) + i : i - 1;
        return v[static_cast<std::size_t>(std::clamp(k, 0, static_cast<int>(v.size()) - 1))];
    };
    for (const Face& f : faces) {
        const auto found = materials.find(f.material);
        const std::string what = found != materials.end() ? found->second : f.material == "label" ? "label" : "";
        u32 color = 0xFFB4B4B4u;
        if (!what.empty() && what[0] == '#') {
            const unsigned long value = std::strtoul(what.c_str() + 1, nullptr, 16);
            color = MakeColor(static_cast<u8>(value >> 16), static_cast<u8>(value >> 8), static_cast<u8>(value));
        }
        for (std::size_t k = 1; k + 1 < f.corners.size(); ++k) {
            ModelTri t;
            const std::pair<int, int> c3[3] = {f.corners[0], f.corners[k], f.corners[k + 1]};
            for (int i = 0; i < 3; ++i) {
                const auto p = vertex(c3[i].first);
                // (OBJ: y up, z towards the eye; here y down, z away)
                t.p[i][0] = (p[0] - mid[0]) / tall;
                t.p[i][1] = -(p[1] - mid[1]) / tall;
                t.p[i][2] = -(p[2] - mid[2]) / tall;
                const int ti = c3[i].second;
                if (ti != 0 && !vt.empty()) {
                    const int tk = std::clamp(ti < 0 ? static_cast<int>(vt.size()) + ti : ti - 1, 0, static_cast<int>(vt.size()) - 1);
                    t.uv[i][0] = vt[tk][0];
                    t.uv[i][1] = 1.0f - vt[tk][1];
                } else {
                    t.uv[i][0] = t.uv[i][1] = 0.0f;
                }
            }
            // (z was turned: the corners' order too, so they stay clockwise from outside)
            std::swap(t.p[1], t.p[2]);
            std::swap(t.uv[1], t.uv[2]);
            t.color = color;
            t.label = what == "label";
            m.tris.push_back(t);
        }
    }
    return true;
}

/// A model of style.json: {"parts": [{"box": [x, y, z, w, h, d], "color": "#hex", "label": "front"}...]} or
/// {"file": "models/x.obj", "materials": {"name": "#hex" | "label"}}; "labelColor" for a label with no picture.
Model ParseModel(JSContext* ctx, JSValueConst def, const Style& style) {
    Model m;
    const Reader r{ctx, def};
    m.label_color = r.Color("labelColor", m.label_color);
    if (JSValue parts = r.Get("parts"); JS_IsArray(parts)) {
        int64_t n = 0;
        JS_GetLength(ctx, parts, &n);
        for (int64_t k = 0; k < n && k < 200; ++k) {
            JSValue part = JS_GetPropertyUint32(ctx, parts, static_cast<uint32_t>(k));
            if (JS_IsObject(part)) {
                const Reader pr{ctx, part};
                JSValue box = pr.Get("box");
                float b[6] = {0, 0, 0, 0.1f, 0.1f, 0.1f};
                if (JS_IsArray(box)) {
                    for (uint32_t i = 0; i < 6; ++i) {
                        JSValue e = JS_GetPropertyUint32(ctx, box, i);
                        double d = b[i];
                        if (JS_IsNumber(e) && JS_ToFloat64(ctx, &d, e) == 0 && std::isfinite(d)) {
                            b[i] = static_cast<float>(d);
                        }
                        JS_FreeValue(ctx, e);
                    }
                }
                JS_FreeValue(ctx, box);
                AddBox(m, b[0], b[1], b[2], b[3], b[4], b[5], pr.Color("color", 0xFFB4B4B4u), pr.Str("label"));
            }
            JS_FreeValue(ctx, part);
        }
        JS_FreeValue(ctx, parts);
    } else {
        JS_FreeValue(ctx, parts);
    }
    if (const std::string file = r.Str("file"); !file.empty() && !style.folder.empty()) {
        std::map<std::string, std::string> materials;
        if (JSValue mats = r.Get("materials"); JS_IsObject(mats)) {
            JSPropertyEnum* props = nullptr;
            uint32_t count = 0;
            if (JS_GetOwnPropertyNames(ctx, &props, &count, mats, JS_GPN_STRING_MASK | JS_GPN_ENUM_ONLY) == 0) {
                for (uint32_t k = 0; k < count; ++k) {
                    const char* name = JS_AtomToCString(ctx, props[k].atom);
                    JSValue val = JS_GetProperty(ctx, mats, props[k].atom);
                    if (const char* str = JS_IsString(val) ? JS_ToCString(ctx, val) : nullptr) {
                        materials[name ? name : ""] = str;
                        JS_FreeCString(ctx, str);
                    }
                    if (materials[name ? name : ""] != "label") {
                        // (as "#RRGGBB", what the OBJ reader takes: from "#RGB", "#RRGGBBAA" or [r, g, b] too)
                        const u32 color = ParseColor(ctx, val, 0xFFB4B4B4u);
                        char hex[8];
                        std::snprintf(hex, sizeof hex, "#%06X", static_cast<unsigned>(color & 0xFFFFFFu));
                        materials[name ? name : ""] = hex;
                    }
                    JS_FreeValue(ctx, val);
                    JS_FreeCString(ctx, name);
                }
                JS_FreePropertyEnum(ctx, props, count);
            }
            JS_FreeValue(ctx, mats);
        } else {
            JS_FreeValue(ctx, mats);
        }
        LoadObj(style.folder + "/" + file, materials, m);
    }
    return m;
}

/// style.json into `out` (its folder's files are read later, when drawn). False, with out.problem, when it isn't JSON.
/// How bright a colour looks (0..1), and how far apart two are for reading (the WCAG's ratio, 1..21).
float Luma(u32 c) {
    const auto lin = [](u32 v) {
        const float x = v / 255.0f;
        return x <= 0.04045f ? x / 12.92f : std::pow((x + 0.055f) / 1.055f, 2.4f);
    };
    return 0.2126f * lin(c & 0xFF) + 0.7152f * lin((c >> 8) & 0xFF) + 0.0722f * lin((c >> 16) & 0xFF);
}
float Contrast(u32 a, u32 b) {
    const float la = Luma(a), lb = Luma(b);
    return (std::max(la, lb) + 0.05f) / (std::min(la, lb) + 0.05f);
}
u32 Rgb(u32 c) { return c & 0x00FFFFFFu; }
/// `to`'s colour with `keep`'s alpha.
u32 Recolor(u32 keep, u32 to) { return (keep & 0xFF000000u) | Rgb(to); }

/// A colour of the theme a style asks for ("light", "dark"; else the one in use), without changing the menu's.
u32 ThemeRole(const std::string& theme, const char* role) {
    u32* slot = ColorRole(role);
    if (!slot) {
        return 0xFF000000u;
    }
    if (theme != "light" && theme != "dark") {
        return *slot;
    }
    u32 kept[std::size(kColorRoles)];
    for (std::size_t k = 0; k < std::size(kColorRoles); ++k) {
        kept[k] = *ColorRole(kColorRoles[k]);
    }
    const bool was_light = g_theme_light;
    ApplyTheme(theme == "light");
    const u32 out = *slot;
    for (std::size_t k = 0; k < std::size(kColorRoles); ++k) {
        *ColorRole(kColorRoles[k]) = kept[k];
    }
    g_theme_light = was_light;
    return out;
}

/// What a style's colours were before the user's look changed them.
struct LookBefore {
    u32 accent{}, text{}, text_dim{}, panel{};
    bool background{}, background2{}, accent_set{}, text_set{}, panel_set{};
    bool auto_text{}; // (the user changed the background, and its text was then hard to read: it was chosen anew)
};

/// The user's look, once the style is read: what refers to the palette by name already follows it; the rest of what the
/// colours it changed were used for is found here (a style that names none of them still changes), and so are its fonts,
/// sizes, shadow and glass. An image or a game's picture in the background is never touched.
void FinishLook(Style& out, const StyleLook& look, const LookBefore& was, const std::string& json) {
    const auto named = [&](const char* name) { return json.find(std::string{"$"} + name) != std::string::npos; };
    const auto pal = [&](const char* name) { return StyleColor(out, name); };
    const u32 accent = pal("accent"), text = pal("text"), text_dim = pal("textDim"), panel = pal("panel");
    const u32 bg = pal("background"), bg2 = pal("background2");
    if (was.accent_set && !named("accent")) {
        const auto swap = [&](u32& c) {
            if (c != 0 && Rgb(c) == Rgb(was.accent)) {
                c = Recolor(c, accent);
            }
        };
        if (out.outline_color) {
            out.outline_color = Recolor(out.outline_color, accent);
        }
        out.launch.ring = Recolor(out.launch.ring, accent);
        for (Style::Text& t : out.texts) {
            swap(t.color);
        }
        for (Style::Button& b : out.buttons) {
            swap(b.color), swap(b.ring), swap(b.background), swap(b.active_background);
        }
        for (Style::Panel& p : out.panels) {
            swap(p.top), swap(p.bottom);
        }
        swap(out.title_color), swap(out.subtitle_color), swap(out.folder_color);
    }
    if (was.text_set && !named("text")) {
        // (each of its own text colours to the new text or the new secondary text, by which of the old two it was nearer;
        // the accent's stays the accent's)
        const auto swap = [&](u32& c) {
            if (c == 0 || (was.accent_set && Rgb(c) == Rgb(accent)) || Rgb(c) == Rgb(was.accent)) {
                return;
            }
            const float l = Luma(c);
            c = Recolor(c, std::abs(l - Luma(was.text)) <= std::abs(l - Luma(was.text_dim)) ? text : text_dim);
        };
        for (Style::Text& t : out.texts) {
            swap(t.color);
        }
        swap(out.title_color), swap(out.subtitle_color), swap(out.folder_color);
    }
    if (was.panel_set && !named("panel")) {
        for (Style::Panel& p : out.panels) {
            if (p.kind == "image") {
                continue;
            }
            const bool shaded = Rgb(p.top) != Rgb(p.bottom);
            p.top = Recolor(p.top, panel);
            p.bottom = Recolor(p.bottom, shaded ? MixColor(panel, MakeColor(0, 0, 0), 0.08f) : panel);
        }
        for (StyleLayer& l : out.background) {
            if (l.type == "bar") {
                l.top = Recolor(l.top, panel);
                l.bottom = Recolor(l.bottom, MixColor(panel, MakeColor(0, 0, 0), 0.12f));
            }
        }
        out.plate_color = panel;
    }
    if ((was.background || was.background2) && !named("background") && !named("background2")) {
        // (the colour of the screen at a height: from the one to the other, top to bottom)
        const auto at = [&](float y, bool floor) { return MixColor(bg, bg2, floor ? 0.62f : std::clamp(y, 0.0f, 1.0f)); };
        const u32 faint = MixColor(bg, text, 0.10f);
        for (StyleLayer& l : out.background) {
            if (l.type == "gradient") {
                l.top = Recolor(l.top, at(l.from, l.from_floor));
                l.bottom = Recolor(l.bottom, at(l.to, l.to_floor));
            } else if (l.type == "checker") {
                l.top = Recolor(l.top, bg);
                l.color = Recolor(l.color, MixColor(bg, text, 0.07f));
            } else if (l.type == "grid" || l.type == "scanlines") {
                l.color = Recolor(l.color, faint);
            }
        }
        if (out.background.empty()) {
            out.colors["wall"] = bg;
            out.colors["horizon"] = MixColor(bg, bg2, 0.55f);
            out.colors["floorNear"] = bg2;
            out.colors["floorFar"] = MixColor(bg2, MakeColor(0, 0, 0), 0.5f);
        }
    }
    // (each text, and each button's icon, legible on what is under it: a panel, else the background at its height)
    {
        const auto over = [](u32 top, u32 under) {
            const float a = ((top >> 24) & 0xFF) / 255.0f;
            return MixColor(under | 0xFF000000u, top | 0xFF000000u, a);
        };
        const auto background_at = [&](float y) {
            u32 c = MakeColor(0, 0, 0);
            bool any = false;
            for (const StyleLayer& l : out.background) {
                const float a = std::clamp(l.alpha, 0.0f, 1.0f);
                if (l.type == "gradient") {
                    const float from = l.from_floor ? 0.62f : l.from, to = l.to_floor ? 0.62f : l.to;
                    const float yy = y / 720.0f;
                    if (yy >= from && yy <= to + 0.001f) {
                        const u32 g = MixColor(l.top, l.bottom, to > from ? (yy - from) / (to - from) : 0.0f);
                        c = over((g & 0x00FFFFFFu) | static_cast<u32>(((g >> 24) & 0xFF) * a) << 24, c);
                        any = true;
                    }
                } else if (l.type == "checker") {
                    c = over((l.top & 0x00FFFFFFu) | static_cast<u32>(((l.top >> 24) & 0xFF) * a) << 24, c);
                    any = true;
                } else if (l.type == "bar") {
                    const bool bottom = !(l.y < 0.5f && l.from < 0.5f);
                    const float edge = l.from * 720.0f;
                    if (bottom ? y >= edge : y <= edge) {
                        c = over((l.top & 0x00FFFFFFu) | static_cast<u32>(((l.top >> 24) & 0xFF) * a) << 24, c);
                        any = true;
                    }
                }
            }
            if (!any) {
                c = out.background.empty() ? MixColor(StyleColor(out, "wall"), StyleColor(out, "horizon"), y / 720.0f) : bg;
            }
            return c;
        };
        const auto under_at = [&](float x, float y) {
            u32 c = background_at(y);
            for (const Style::Panel& p : out.panels) {
                if (p.kind != "image" && x >= p.x && x <= p.x + p.w && y >= p.y && y <= p.y + p.h) {
                    c = over(MixColor(p.top, p.bottom, p.h > 0 ? (y - p.y) / p.h : 0.0f), c);
                }
            }
            return c;
        };
        const u32 white = MakeColor(0xF7, 0xF8, 0xFA), ink = MakeColor(0x1A, 0x1E, 0x24);
        const auto legible = [&](u32& c, float x, float y, float need) {
            const u32 under = under_at(x, y);
            const u32 now = c ? c : text;
            if (Contrast(now, under) >= need) {
                return;
            }
            const u32 pick = Contrast(text, under) >= need ? text : Luma(under) < 0.3f ? white : ink;
            c = (now & 0xFF000000u) | Rgb(pick);
        };
        for (Style::Text& t : out.texts) {
            const float x = t.x < 0 ? 640.0f : t.align == "center" ? t.x : t.align == "right" ? t.x - t.size * 2.0f : t.x + t.size * 2.0f;
            legible(t.color, x, t.y - t.size * 0.35f, 3.0f);
        }
        const auto y_of = [](int y) { return static_cast<float>(y < 0 ? 720 + y : y); };
        if (out.show_title) {
            legible(out.title_color, out.title_x < 0 ? 640.0f : static_cast<float>(out.title_x), y_of(out.title_y) - out.title_size * 0.35f, 3.0f);
        }
        if (out.show_subtitle) {
            u32 dim = out.subtitle_color ? out.subtitle_color : text_dim;
            legible(dim, out.subtitle_x < 0 ? 640.0f : static_cast<float>(out.subtitle_x), y_of(out.subtitle_y) - out.subtitle_size * 0.35f, 2.6f);
            out.subtitle_color = dim;
        }
        if (out.show_clock) {
            legible(out.clock_color, out.clock_x < 0 ? 640.0f : static_cast<float>(out.clock_x + out.clock_size), out.clock_y - out.clock_size * 0.35f, 3.0f);
        }
        if (out.folder_title) {
            legible(out.folder_color, static_cast<float>(out.folder_x + 40), static_cast<float>(out.folder_y + out.folder_size / 2), 3.0f);
        }
        for (Style::Button& b : out.buttons) {
            if (!b.file.empty()) {
                continue;
            }
            const u32 under = under_at(b.x, b.y);
            const u32 face = over(b.background, under);
            if (Contrast(b.color, face) < 2.6f) {
                b.color = (b.color & 0xFF000000u) | Rgb(Luma(face) < 0.3f ? white : ink);
            }
            if (b.active_color) {
                const u32 on = over(b.active_background ? b.active_background : b.background, under);
                if (Contrast(b.active_color, on) < 2.6f) {
                    b.active_color = (b.active_color & 0xFF000000u) | Rgb(Luma(on) < 0.3f ? white : ink);
                }
            }
        }
    }
    // (fonts and sizes)
    if (look.font == "pixel") {
        out.pixel_font = out.pixel_font ? out.pixel_font : 3;
    } else if (look.font == "menu" || look.font == "bold") {
        out.pixel_font = 0;
    }
    out.text_bold = look.font == "bold";
    if (look.text_size > 0.0f) {
        const float k = std::clamp(look.text_size, 0.7f, 1.6f);
        const auto grow = [&](int& size, int lo, int hi) { size = std::clamp(static_cast<int>(std::lround(size * k)), lo, hi); };
        grow(out.title_size, 10, 120), grow(out.subtitle_size, 10, 120), grow(out.clock_size, 10, 96);
        grow(out.battery_size, 10, 64), grow(out.folder_size, 10, 64);
        for (Style::Text& t : out.texts) {
            grow(t.size, 8, 96);
        }
        for (Style::Button& b : out.buttons) {
            b.text_size = std::clamp(b.text_size * k, 8.0f, 64.0f);
        }
        out.text_scale = k;
    }
    // (a shadow under the text: asked for, or when the text and what it is on are too near each other to read well)
    bool unknown = false; // (a picture under the text: how light it is isn't known)
    for (const StyleLayer& l : out.background) {
        unknown = unknown || l.type == "image" || l.type == "selected";
    }
    float worst = Contrast(text, MixColor(bg, bg2, 0.5f));
    worst = std::min(worst, std::min(Contrast(text, bg), Contrast(text, bg2)));
    const bool hard = worst < 4.5f || (unknown && (was.text_set || was.background));
    if (look.shadow == "on" || (look.shadow.empty() && hard && !look.Empty())) {
        out.text_shadow = Luma(text) > 0.4f ? MakeColor(0, 0, 0, 0xB4) : MakeColor(0xFF, 0xFF, 0xFF, 0x96);
    } else if (look.shadow == "off") {
        out.text_shadow = 0;
    }
    // (glass)
    if (look.glass == "on") {
        out.glass_plates = out.glass_panels = true;
    } else if (look.glass == "off") {
        out.glass_off = true;
        out.glass_plates = out.glass_panels = out.glass_buttons = false;
        for (Style::Panel& p : out.panels) {
            p.glass = false;
        }
        for (Style::Button& b : out.buttons) {
            b.glass = false;
        }
    }
    if (look.glass_blur >= 0.0f) {
        out.glass.blur = std::clamp(look.glass_blur, 0.0f, 64.0f);
    }
    if (look.glass_tint) {
        out.glass.top = look.glass_tint;
        out.glass.bottom = Recolor(MakeColor(0, 0, 0, static_cast<u8>(((look.glass_tint >> 24) & 0xFF) * 6 / 10)), look.glass_tint);
    }
}

bool ParseStyle(const std::string& text, Style& out, const StyleLook* look = nullptr) {
    JSRuntime* rt = JS_NewRuntime();
    JSContext* ctx = JS_NewContext(rt);
    JSValue root = JS_ParseJSON(ctx, text.data(), text.size(), "style.json");
    bool ok = !JS_IsException(root) && JS_IsObject(root);
    LookBefore was;
    if (!ok) {
        JSValue e = JS_GetException(ctx);
        const char* s = JS_ToCString(ctx, e);
        out.problem = std::string{"invalid JSON in style.json: "} + (s ? s : "?");
        JS_FreeCString(ctx, s);
        JS_FreeValue(ctx, e);
    } else {
        const Reader r{ctx, root};
        out.name = r.Str("name", out.id);
        out.author = r.Str("author");
        out.description = r.Str("description");
        out.native = out.builtin ? r.Str("native") : std::string{};
        out.endless = r.Bool("endless", true);
        const bool endless_said = [&] {
            JSValue e = r.Get("endless");
            const bool said = !JS_IsUndefined(e);
            JS_FreeValue(ctx, e);
            return said;
        }();
        out.folders = r.Bool("folders", false);
        out.only = r.Str("only");
        out.theme = r.Str("theme", "user");
        out.layout_name = r.Str("layout", "layout.js");
        if (JSValue arr = r.Get("arrange"); JS_IsObject(arr)) {
            const Reader a{ctx, arr};
            out.arrange = true;
            out.arrange_columns = std::clamp(static_cast<int>(a.Num("columns", 4)), 1, 12);
            out.arrange_rows = std::clamp(static_cast<int>(a.Num("rows", 3)), 1, 8);
            JS_FreeValue(ctx, arr);
        } else {
            JS_FreeValue(ctx, arr);
        }
        if (JSValue nav = r.Get("navigation"); JS_IsObject(nav)) {
            const Reader n{ctx, nav};
            out.navigation = n.Str("type", "line");
            out.columns = std::max(1, static_cast<int>(n.Num("columns", 1)));
            out.select = n.Str("select", "");
            JS_FreeValue(ctx, nav);
        } else {
            JS_FreeValue(ctx, nav);
        }
        if (!endless_said && (out.arrange || out.navigation == "grid")) {
            out.endless = false; // (a grid that doesn't say: its rows end)
        }
        // (its palette: its own names first, then what its colours give the menu's names; the user's look over them)
        // (a name may be another's, "$accent": the ones before it are known as it is read, and it follows the user's below)
        g_palette = &out.palette;
        std::vector<std::pair<std::string, std::string>> refs; // (name, "$other" or "$other/AA")
        JSValue pal = r.Get("palette");
        if (JS_IsObject(pal)) {
            JSPropertyEnum* props = nullptr;
            uint32_t count = 0;
            if (JS_GetOwnPropertyNames(ctx, &props, &count, pal, JS_GPN_STRING_MASK | JS_GPN_ENUM_ONLY) == 0) {
                for (uint32_t k = 0; k < count && k < 48; ++k) {
                    const char* name = JS_AtomToCString(ctx, props[k].atom);
                    JSValue v = JS_GetProperty(ctx, pal, props[k].atom);
                    if (name) {
                        out.palette[name] = ParseColor(ctx, v, 0xFF000000u);
                        if (JS_IsString(v)) {
                            if (const char* text = JS_ToCString(ctx, v)) {
                                if (text[0] == '$') {
                                    refs.emplace_back(name, text + 1);
                                }
                                JS_FreeCString(ctx, text);
                            }
                        }
                    }
                    JS_FreeValue(ctx, v);
                    JS_FreeCString(ctx, name);
                }
                JS_FreePropertyEnum(ctx, props, count);
            }
        }
        JS_FreeValue(ctx, pal);
        g_palette = &out.palette;
        if (JSValue colors = r.Get("colors"); JS_IsObject(colors)) {
            for (const char* role : kColorRoles) {
                JSValue v = JS_GetPropertyStr(ctx, colors, role);
                if (!JS_IsUndefined(v)) {
                    out.colors[role] = ParseColor(ctx, v, 0xFF000000u);
                }
                JS_FreeValue(ctx, v);
            }
            JS_FreeValue(ctx, colors);
        } else {
            JS_FreeValue(ctx, colors);
        }
        {
            const auto role = [&](const char* name) {
                const auto it = out.colors.find(name);
                return it != out.colors.end() ? it->second : ThemeRole(out.theme, name);
            };
            const auto fill = [&](const char* name, u32 color) { out.palette.emplace(name, color); };
            fill("background", role("background"));
            fill("background2", MixColor(out.palette["background"], MakeColor(0, 0, 0), Luma(out.palette["background"]) > 0.4f ? 0.10f : 0.35f));
            fill("accent", role("accent"));
            fill("text", role("text"));
            fill("textDim", role("textDim"));
            fill("panel", role("surface"));
        }
        // (a name of the palette that is another's, "$accent": that one's colour, as it stands after the user's look)
        const auto follow_refs = [&] {
            for (int pass = 0; pass < 2; ++pass) {
                for (const auto& [name, ref] : refs) {
                    if (look && look->colors.count(name) > 0) {
                        continue;
                    }
                    std::string other = ref;
                    unsigned long alpha = 0x100;
                    if (const std::size_t slash = other.find('/'); slash != std::string::npos) {
                        alpha = std::strtoul(other.c_str() + slash + 1, nullptr, 16);
                        other.erase(slash);
                    }
                    if (const auto it = out.palette.find(other); it != out.palette.end() && other != name) {
                        out.palette[name] = alpha <= 0xFF ? (it->second & 0x00FFFFFFu) | static_cast<u32>(alpha) << 24 : it->second;
                    }
                }
            }
        };
        if (!look) {
            follow_refs();
        }
        if (look) {
            was.accent = out.palette["accent"], was.text = out.palette["text"], was.text_dim = out.palette["textDim"];
            was.panel = out.palette["panel"];
            for (const auto& [name, color] : look->colors) {
                out.palette[name] = color | (color >> 24 == 0 ? 0xFF000000u : 0u);
            }
            follow_refs(); // (a name that is another's: the user's colour of that other one, unless the user chose it too)
            was.background = look->colors.count("background") > 0;
            was.background2 = look->colors.count("background2") > 0;
            was.accent_set = look->colors.count("accent") > 0;
            was.text_set = look->colors.count("text") > 0;
            was.panel_set = look->colors.count("panel") > 0;
            u32& bg = out.palette["background"];
            u32& bg2 = out.palette["background2"];
            if (was.background && !was.background2) {
                bg2 = MixColor(bg, MakeColor(0, 0, 0), Luma(bg) > 0.4f ? 0.12f : 0.40f);
            }
            if ((was.background || was.background2) && !was.text_set) {
                // (the text kept legible on the new background: the style's, else white or near black)
                const u32 mid = MixColor(bg, bg2, 0.5f);
                if (Contrast(out.palette["text"], mid) < 3.0f) {
                    const bool dark = Luma(mid) < 0.3f;
                    out.palette["text"] = dark ? MakeColor(0xF5, 0xF7, 0xFA) : MakeColor(0x1C, 0x20, 0x26);
                    out.palette["textDim"] = dark ? MakeColor(0xB8, 0xC0, 0xCA) : MakeColor(0x55, 0x5F, 0x6B);
                    was.auto_text = true;
                }
            }
            // (and the menu's own colours of those names, for its screens and its own drawing of the shelf)
            const u32 accent = out.palette["accent"], text = out.palette["text"], dim = out.palette["textDim"], panel = out.palette["panel"];
            if (was.accent_set) {
                out.colors["accent"] = accent;
                out.colors["accentDim"] = MixColor(accent, out.palette["background"], 0.55f);
                out.colors["focus"] = accent;
                out.colors["onAccent"] = Luma(accent) > 0.45f ? MakeColor(0x14, 0x16, 0x1A) : MakeColor(0xFF, 0xFF, 0xFF);
            }
            if (was.text_set || was.auto_text) {
                out.colors["text"] = text;
                out.colors["textDim"] = dim;
            }
            if (was.panel_set) {
                out.colors["surface"] = panel;
                out.colors["surfaceHi"] = MixColor(panel, text, 0.08f);
                out.colors["rail"] = panel;
                out.colors["badge"] = MixColor(panel, text, 0.16f);
            }
            if (was.background || was.background2) {
                out.colors["background"] = bg;
                out.colors["line"] = MixColor(bg, text, 0.18f);
                out.colors["hintBar"] = MixColor(bg, text, 0.07f);
            }
        }
        JSValue bg = r.Get("background");
        if (JS_IsArray(bg)) {
            int64_t n = 0;
            JS_GetLength(ctx, bg, &n);
            for (int64_t k = 0; k < n && k < 32; ++k) {
                JSValue l = JS_GetPropertyUint32(ctx, bg, static_cast<uint32_t>(k));
                if (JS_IsObject(l)) {
                    const Reader lr{ctx, l};
                    StyleLayer layer;
                    layer.type = lr.Str("type", "gradient");
                    layer.color = lr.Color("color", 0xFFFFFFFFu);
                    layer.top = lr.Color("top", kColShelfTop);
                    layer.bottom = lr.Color("bottom", kColShelfHorizon);
                    ParseEdge(ctx, l, "from", layer.from, layer.from_floor);
                    ParseEdge(ctx, l, "to", layer.to, layer.to_floor);
                    layer.file = lr.Str("file");
                    layer.fit = lr.Str("fit", "cover");
                    layer.alpha = static_cast<float>(lr.Num("alpha", 1.0));
                    float a = 0, b = 0;
                    if (lr.Pair("scroll", a, b)) {
                        layer.scroll_x = a, layer.scroll_y = b;
                    }
                    if (lr.Pair("size", a, b)) {
                        layer.size_min = a, layer.size_max = b;
                    } else if (lr.Has("size")) {
                        layer.size_min = layer.size_max = static_cast<float>(lr.Num("size", layer.size_min));
                    }
                    layer.line = std::clamp(static_cast<float>(lr.Num("line", 1)), 0.0f, 40.0f);
                    layer.flat = std::clamp(static_cast<float>(lr.Num("flat", 0.6)), 0.0f, 1.0f);
                    if (JSValue p = lr.Get("pulse"); JS_IsArray(p)) {
                        JSValue x = JS_GetPropertyUint32(ctx, p, 0), y = JS_GetPropertyUint32(ctx, p, 1), z = JS_GetPropertyUint32(ctx, p, 2);
                        double dx = 1, dy = 1, dz = 0;
                        JS_ToFloat64(ctx, &dx, x), JS_ToFloat64(ctx, &dy, y), JS_ToFloat64(ctx, &dz, z);
                        layer.pulse_min = static_cast<float>(dx), layer.pulse_max = static_cast<float>(dy), layer.pulse_period = static_cast<float>(dz);
                        JS_FreeValue(ctx, x), JS_FreeValue(ctx, y), JS_FreeValue(ctx, z);
                        JS_FreeValue(ctx, p);
                    } else {
                        JS_FreeValue(ctx, p);
                    }
                    layer.x = static_cast<float>(lr.Num("x", 0.5));
                    layer.y = static_cast<float>(lr.Num("y", 0.5));
                    layer.radius = static_cast<float>(lr.Num("radius", 300));
                    layer.count = std::clamp(static_cast<int>(lr.Num("count", 3)), 0, 400);
                    layer.speed = static_cast<float>(lr.Num("speed", 1));
                    layer.amplitude = static_cast<float>(lr.Num("amplitude", 30));
                    layer.wavelength = std::max(20.0f, static_cast<float>(lr.Num("wavelength", 400)));
                    layer.thickness = static_cast<float>(lr.Num("thickness", 80));
                    layer.seed = static_cast<int>(lr.Num("seed", 1));
                    layer.images = lr.Str("images", layer.images);
                    layer.fallback = lr.Str("fallback", layer.fallback);
                    out.background.push_back(std::move(layer));
                }
                JS_FreeValue(ctx, l);
            }
        }
        JS_FreeValue(ctx, bg);
        if (JSValue cover = r.Get("cover"); JS_IsObject(cover)) {
            const Reader c{ctx, cover};
            out.reflection = c.Bool("reflection", true);
            out.floating = c.Bool("float", true);
            out.cases = c.Bool("case", true);
            out.outline_color = c.Color("outline", 0);
            out.pixelate = std::clamp(static_cast<int>(c.Num("pixelate", 0)), 0, 32);
            JS_FreeValue(ctx, cover);
        } else {
            JS_FreeValue(ctx, cover);
        }
        if (JSValue text = r.Get("text"); JS_IsObject(text)) {
            const Reader t{ctx, text};
            out.show_header = t.Bool("header", true);
            out.show_host = t.Bool("host", true);
            out.show_counter = t.Bool("counter", true);
            const auto line = [&](const char* key, bool& show, int& y, int& size) {
                JSValue v = t.Get(key);
                if (JS_IsBool(v)) {
                    show = JS_ToBool(ctx, v) != 0;
                } else if (JS_IsObject(v)) {
                    const Reader l{ctx, v};
                    show = l.Bool("show", true);
                    y = static_cast<int>(l.Num("y", y));
                    size = std::clamp(static_cast<int>(l.Num("size", size)), 10, 120);
                }
                JS_FreeValue(ctx, v);
            };
            // (the title's and subtitle's place across, alignment, wrapping and colour)
            for (const bool sub : {false, true}) {
                JSValue v = t.Get(sub ? "subtitle" : "title");
                if (JS_IsObject(v)) {
                    const Reader l{ctx, v};
                    (sub ? out.subtitle_x : out.title_x) = static_cast<int>(l.Num("x", -1));
                    (sub ? out.subtitle_align : out.title_align) = l.Str("align", "center");
                    (sub ? out.subtitle_color : out.title_color) = l.Color("color", 0u);
                    if (!sub) {
                        out.title_width = static_cast<int>(l.Num("width", 0));
                        out.title_lines = std::clamp(static_cast<int>(l.Num("lines", 1)), 1, 4);
                    }
                }
                JS_FreeValue(ctx, v);
            }
            if (JSValue fol = t.Get("folder"); JS_IsBool(fol)) {
                out.folder_title = JS_ToBool(ctx, fol) != 0;
            } else if (JS_IsObject(fol)) {
                const Reader fr{ctx, fol};
                out.folder_title = fr.Bool("show", true);
                out.folder_x = static_cast<int>(fr.Num("x", out.folder_x));
                out.folder_y = static_cast<int>(fr.Num("y", out.folder_y));
                out.folder_size = std::clamp(static_cast<int>(fr.Num("size", out.folder_size)), 10, 64);
                out.folder_color = fr.Color("color", 0u);
                out.folder_background = fr.Color("background", 0u);
                JS_FreeValue(ctx, fol);
            } else {
                JS_FreeValue(ctx, fol);
            }
            if (JSValue bat = t.Get("battery"); JS_IsBool(bat)) {
                out.show_battery = JS_ToBool(ctx, bat) != 0;
            } else if (JS_IsObject(bat)) {
                const Reader br{ctx, bat};
                out.show_battery = br.Bool("show", true);
                out.battery_x = static_cast<int>(br.Num("x", out.battery_x));
                out.battery_y = static_cast<int>(br.Num("y", out.battery_y));
                out.battery_size = std::clamp(static_cast<int>(br.Num("size", out.battery_size)), 10, 64);
                JS_FreeValue(ctx, bat);
            } else {
                JS_FreeValue(ctx, bat);
            }
            out.text_shadow = t.Color("shadow", 0u);
            if (t.Str("font") == "pixel") {
                out.pixel_font = std::clamp(static_cast<int>(t.Num("pixel", 3)), 2, 8);
            }
            if (JSValue list = t.Get("texts"); JS_IsArray(list)) {
                int64_t n = 0;
                JS_GetLength(ctx, list, &n);
                for (int64_t k = 0; k < n && k < 16; ++k) {
                    JSValue e = JS_GetPropertyUint32(ctx, list, static_cast<uint32_t>(k));
                    if (JS_IsObject(e)) {
                        const Reader er{ctx, e};
                        Style::Text tx;
                        tx.text = er.Str("text");
                        tx.x = static_cast<int>(er.Num("x", -1));
                        tx.y = static_cast<int>(er.Num("y", 40));
                        tx.size = std::clamp(static_cast<int>(er.Num("size", 20)), 8, 96);
                        tx.color = er.Color("color", 0);
                        tx.blink = static_cast<float>(er.Num("blink", 0));
                        tx.align = er.Str("align", "left");
                        out.texts.push_back(std::move(tx));
                    }
                    JS_FreeValue(ctx, e);
                }
                JS_FreeValue(ctx, list);
            } else {
                JS_FreeValue(ctx, list);
            }
            line("title", out.show_title, out.title_y, out.title_size);
            line("subtitle", out.show_subtitle, out.subtitle_y, out.subtitle_size);
            if (JSValue clock = t.Get("clock"); JS_IsObject(clock) || JS_IsBool(clock)) {
                if (JS_IsBool(clock)) {
                    out.show_clock = JS_ToBool(ctx, clock) != 0;
                } else {
                    const Reader cr{ctx, clock};
                    out.show_clock = cr.Bool("show", true);
                    out.clock_x = static_cast<int>(cr.Num("x", -1));
                    out.clock_y = static_cast<int>(cr.Num("y", 40));
                    out.clock_size = std::clamp(static_cast<int>(cr.Num("size", 20)), 10, 96);
                    out.clock_color = cr.Color("color", 0u);
                }
                JS_FreeValue(ctx, clock);
            } else {
                JS_FreeValue(ctx, clock);
            }
            JS_FreeValue(ctx, text);
        } else {
            JS_FreeValue(ctx, text);
        }
        if (JSValue buttons = r.Get("buttons"); JS_IsObject(buttons)) {
            const Reader b{ctx, buttons};
            out.show_corners = b.Bool("corners", true);
            out.focus_sides = b.Bool("sides", false);
            out.key_x = b.Str("x", out.key_x);
            out.key_y = b.Str("y", out.key_y);
            out.labels = b.Bool("labels", true);
            out.start_hint = b.Bool("startHint", false);
            if (JSValue row = b.Get("row"); JS_IsObject(row)) {
                const Reader rr{ctx, row};
                out.button_row_y = static_cast<int>(rr.Num("y", 560));
                out.button_row_gap = static_cast<int>(rr.Num("gap", 100));
                JSValue items = rr.Get("items");
                if (JS_IsArray(items)) {
                    int64_t n = 0;
                    JS_GetLength(ctx, items, &n);
                    for (int64_t k = 0; k < n && k < 10; ++k) {
                        JSValue e = JS_GetPropertyUint32(ctx, items, static_cast<uint32_t>(k));
                        if (const char* str = JS_IsString(e) ? JS_ToCString(ctx, e) : nullptr) {
                            out.button_row.push_back(str);
                            JS_FreeCString(ctx, str);
                        }
                        JS_FreeValue(ctx, e);
                    }
                }
                JS_FreeValue(ctx, items);
                JS_FreeValue(ctx, row);
            } else {
                JS_FreeValue(ctx, row);
            }
            JSValue pills = b.Get("pills");
            if (JS_IsBool(pills)) {
                out.show_pills = JS_ToBool(ctx, pills) != 0;
            } else if (JS_IsArray(pills)) {
                int64_t n = 0;
                JS_GetLength(ctx, pills, &n);
                if (n == 0) {
                    out.show_pills = false;
                }
                for (int64_t k = 0; k < n && k < 12; ++k) {
                    JSValue p = JS_GetPropertyUint32(ctx, pills, static_cast<uint32_t>(k));
                    if (JS_IsObject(p)) {
                        const Reader pr{ctx, p};
                        out.pills.push_back({pr.Str("action"), pr.Str("label")});
                    }
                    JS_FreeValue(ctx, p);
                }
            }
            JS_FreeValue(ctx, pills);
            JS_FreeValue(ctx, buttons);
        } else {
            JS_FreeValue(ctx, buttons);
        }
        JSValue panels = r.Get("panels");
        if (JS_IsArray(panels)) {
            int64_t n = 0;
            JS_GetLength(ctx, panels, &n);
            for (int64_t k = 0; k < n && k < 32; ++k) {
                JSValue e = JS_GetPropertyUint32(ctx, panels, static_cast<uint32_t>(k));
                if (JS_IsObject(e)) {
                    const Reader pr{ctx, e};
                    Style::Panel p;
                    p.kind = pr.Str("type", pr.Has("file") ? "image" : "box");
                    p.x = static_cast<float>(pr.Num("x", 0)), p.y = static_cast<float>(pr.Num("y", 0));
                    p.w = static_cast<float>(pr.Num("w", 100)), p.h = static_cast<float>(pr.Num("h", 40));
                    p.radius = static_cast<float>(pr.Num("radius", 12));
                    p.top = pr.Color("top", pr.Color("color", p.top));
                    p.bottom = pr.Color("bottom", p.top);
                    p.file = pr.Str("file");
                    p.alpha = static_cast<float>(pr.Num("alpha", 1));
                    p.shadow = pr.Bool("shadow", false);
                    p.glass = pr.Bool("glass", false);
                    out.panels.push_back(std::move(p));
                }
                JS_FreeValue(ctx, e);
            }
        }
        JS_FreeValue(ctx, panels);
        JSValue buttons = r.Get("buttons");
        if (JS_IsObject(buttons)) {
            JSValue items = JS_GetPropertyStr(ctx, buttons, "items");
            if (JS_IsArray(items)) {
                int64_t n = 0;
                JS_GetLength(ctx, items, &n);
                for (int64_t k = 0; k < n && k < 16; ++k) {
                    JSValue e = JS_GetPropertyUint32(ctx, items, static_cast<uint32_t>(k));
                    if (JS_IsObject(e)) {
                        const Reader br{ctx, e};
                        Style::Button b;
                        b.action = br.Str("action");
                        b.x = static_cast<float>(br.Num("x", 0)), b.y = static_cast<float>(br.Num("y", 0));
                        b.size = static_cast<float>(br.Num("size", 64));
                        b.w = static_cast<float>(br.Num("w", 0));
                        b.h = static_cast<float>(br.Num("h", 0));
                        b.shape = br.Str("shape", "circle");
                        b.background = br.Color("background", b.background);
                        b.color = br.Color("color", b.color);
                        b.icon = br.Str("icon");
                        b.file = br.Str("file");
                        b.hint = br.Bool("hint", true);
                        b.ring = br.Color("ring", 0u);
                        b.ring_width = std::clamp(static_cast<float>(br.Num("ringWidth", 3)), 0.0f, 20.0f);
                        b.text = br.Str("text");
                        b.text_size = std::clamp(static_cast<float>(br.Num("textSize", 16)), 8.0f, 64.0f);
                        b.shadow = br.Bool("shadow", true);
                        b.active_background = br.Color("activeBackground", 0u);
                        b.active_color = br.Color("activeColor", 0u);
                        b.glass = br.Bool("glass", false);
                        out.buttons.push_back(std::move(b));
                    }
                    JS_FreeValue(ctx, e);
                }
            }
            JS_FreeValue(ctx, items);
        }
        JS_FreeValue(ctx, buttons);
        if (JSValue models = r.Get("models"); JS_IsObject(models)) {
            JSPropertyEnum* props = nullptr;
            uint32_t count = 0;
            if (JS_GetOwnPropertyNames(ctx, &props, &count, models, JS_GPN_STRING_MASK | JS_GPN_ENUM_ONLY) == 0) {
                for (uint32_t k = 0; k < count && k < 32; ++k) {
                    const char* name = JS_AtomToCString(ctx, props[k].atom);
                    JSValue def = JS_GetProperty(ctx, models, props[k].atom);
                    if (name && JS_IsObject(def)) {
                        out.models[name] = ParseModel(ctx, def, out);
                    }
                    JS_FreeValue(ctx, def);
                    JS_FreeCString(ctx, name);
                }
                JS_FreePropertyEnum(ctx, props, count);
            }
            JS_FreeValue(ctx, models);
        } else {
            JS_FreeValue(ctx, models);
        }
        if (JSValue snd = r.Get("sounds"); JS_IsObject(snd)) {
            const Reader sr{ctx, snd};
            for (const char* name : {"move", "focus", "select", "start", "back", "open", "close", "page", "style", "carry", "drop", "error",
                                     "ask", "toggle"}) {
                if (std::string file = sr.Str(name); !file.empty()) {
                    out.sounds[name] = file;
                }
            }
            out.sounds_volume = std::clamp(static_cast<float>(sr.Num("volume", 1)), 0.0f, 1.0f);
            JS_FreeValue(ctx, snd);
        } else {
            JS_FreeValue(ctx, snd);
        }
        if (JSValue mus = r.Get("music"); JS_IsString(mus)) {
            out.music = r.Str("music");
            JS_FreeValue(ctx, mus);
        } else if (JS_IsObject(mus)) {
            const Reader mr{ctx, mus};
            out.music = mr.Str("file");
            out.music_volume = std::clamp(static_cast<float>(mr.Num("volume", 0.7)), 0.0f, 1.0f);
            out.music_loop = mr.Bool("loop", true);
            if (JSValue pg = mr.Get("perGame"); JS_IsBool(pg)) {
                out.music_per_game = JS_ToBool(ctx, pg) ? "/nx2-flow/music" : "";
                JS_FreeValue(ctx, pg);
            } else {
                JS_FreeValue(ctx, pg);
                out.music_per_game = mr.Str("perGame");
            }
            JS_FreeValue(ctx, mus);
        } else {
            JS_FreeValue(ctx, mus);
        }
        if (JSValue la = r.Get("launch"); JS_IsObject(la)) {
            const Reader l{ctx, la};
            StyleLaunch& L = out.launch;
            L.screen = l.Str("screen", "");
            L.intro = l.Str("intro", "fade");
            L.seconds = std::clamp(static_cast<float>(l.Num("seconds", 1.2)), 0.2f, 6.0f);
            L.images = l.Str("images", L.images);
            L.fallback = l.Str("fallback", "icon");
            L.backdrop = l.Color("backdrop", L.backdrop);
            L.frame_top = l.Color("frameTop", L.frame_top);
            L.frame_bottom = l.Color("frameBottom", L.frame_bottom);
            L.border = l.Color("border", L.border);
            L.bar = l.Color("bar", L.bar);
            L.button = l.Color("button", L.button);
            L.button_text = l.Color("buttonText", L.button_text);
            L.ring = l.Color("ring", L.ring);
            L.text = l.Color("text", L.text);
            L.text_dim = l.Color("textDim", L.text_dim);
            L.start_label = l.Str("startLabel", L.start_label);
            L.back_label = l.Str("backLabel", L.back_label);
            L.arrows = l.Bool("arrows", true);
            L.banner = l.Str("banner", L.banner);
            if (L.banner != "beside" && L.banner != "none") {
                L.banner = "beside";
            }
            L.banner_sound = l.Bool("bannerSound", L.banner_sound);
            L.info = l.Bool("info", true);
            L.gear = l.Bool("gear", true);
            L.sound = l.Str("sound", "start");
            JS_FreeValue(ctx, la);
        } else {
            JS_FreeValue(ctx, la);
        }
        if (JSValue me = r.Get("media"); JS_IsObject(me)) {
            const Reader m{ctx, me};
            StyleMedia& M = out.media;
            M.enabled = m.Bool("enabled", true);
            M.folder = m.Str("folder", M.folder);
            while (M.folder.size() > 1 && M.folder.back() == '/') {
                M.folder.pop_back();
            }
            if (JSValue ex = m.Get("extensions"); JS_IsArray(ex)) {
                int64_t n = 0;
                JS_GetLength(ctx, ex, &n);
                M.extensions.clear();
                for (int64_t k = 0; k < n && k < 16; ++k) {
                    JSValue e = JS_GetPropertyUint32(ctx, ex, static_cast<uint32_t>(k));
                    if (const char* s = JS_IsString(e) ? JS_ToCString(ctx, e) : nullptr) {
                        std::string x = s;
                        JS_FreeCString(ctx, s);
                        if (!x.empty() && x[0] == '.') {
                            x.erase(0, 1);
                        }
                        for (char& ch : x) {
                            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                        }
                        if (!x.empty()) {
                            M.extensions.push_back(x);
                        }
                    }
                    JS_FreeValue(ctx, e);
                }
                JS_FreeValue(ctx, ex);
            } else {
                JS_FreeValue(ctx, ex);
            }
            JS_FreeValue(ctx, me);
        } else if (JS_IsBool(me)) {
            out.media.enabled = JS_ToBool(ctx, me) != 0;
        } else {
            JS_FreeValue(ctx, me);
        }
        if (JSValue cursor = r.Get("cursor"); JS_IsObject(cursor)) {
            const Reader c{ctx, cursor};
            out.cursor_file = c.Str("image");
            out.cursor_shape = c.Str("shape");
            float a = 0, b = 0;
            if (c.Pair("hotspot", a, b)) {
                out.cursor_hot_x = static_cast<int>(a), out.cursor_hot_y = static_cast<int>(b);
            }
            out.cursor_size = std::clamp(static_cast<int>(c.Num("size", 48)), 8, 256);
            out.cursor_player = c.Bool("player", false);
            out.cursor_player_text = c.Str("playerText", "P1");
            out.cursor_player_color = c.Color("playerColor", out.cursor_player_color);
            out.cursor_color = c.Color("color", 0);
            out.cursor_outline = c.Color("outline", 0);
            JS_FreeValue(ctx, cursor);
        } else {
            JS_FreeValue(ctx, cursor);
        }
    }
    if (ok) {
        const Reader r{ctx, root};
        // (glass: true, or how it looks and what is glass)
        if (JSValue gl = r.Get("glass"); JS_IsBool(gl)) {
            out.glass_plates = JS_ToBool(ctx, gl) != 0;
        } else if (JS_IsObject(gl)) {
            const Reader g{ctx, gl};
            GlassLook& G = out.glass;
            G.blur = std::clamp(static_cast<float>(g.Num("blur", G.blur)), 0.0f, 64.0f);
            G.top = g.Color("top", g.Color("tint", G.top));
            G.bottom = g.Color("bottom", g.Has("tint") || g.Has("top") ? MixColor(G.top, G.top & 0x00FFFFFFu, 0.4f) : G.bottom);
            G.edge = g.Color("edge", G.edge);
            G.edge_width = std::clamp(static_cast<float>(g.Num("edgeWidth", G.edge_width)), 0.0f, 8.0f);
            G.shine = std::clamp(static_cast<float>(g.Num("shine", G.shine)), 0.0f, 1.0f);
            G.saturation = std::clamp(static_cast<float>(g.Num("saturation", G.saturation)), 0.0f, 3.0f);
            out.glass_plates = g.Bool("plates", false);
            out.glass_panels = g.Bool("panels", false);
            out.glass_buttons = g.Bool("buttons", false);
            JS_FreeValue(ctx, gl);
        } else {
            JS_FreeValue(ctx, gl);
        }
        if (look) {
            FinishLook(out, *look, was, text);
            out.look = *look;
        }
    }
    g_palette = nullptr;
    JS_FreeValue(ctx, root);
    JS_FreeContext(ctx);
    JS_FreeRuntime(rt);
    return ok;
}

const BuiltinStyle* Builtin(const std::string& id) {
    for (const BuiltinStyle& b : kBuiltinStyles) {
        if (id == b.id) {
            return &b;
        }
    }
    return nullptr;
}

// ---------------------------------------------------------------------------------------------- drawing a background

float Hash(int a, int b) {
    u32 h = static_cast<u32>(a) * 374761393u + static_cast<u32>(b) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return static_cast<float>((h ^ (h >> 16)) & 0xFFFF) / 65535.0f;
}

u32 Faded(u32 color, float alpha) {
    const float a = ((color >> 24) & 0xFF) / 255.0f * std::clamp(alpha, 0.0f, 1.0f);
    return WithAlpha(color, static_cast<u8>(a * 255.0f + 0.5f));
}

/// A picture into a rectangle, in software: the nearest pixel, its alpha kept.
void BlitSoft(Canvas& c, const Image& img, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, float alpha) {
    const int xa = std::max(0, static_cast<int>(x0)), xb = std::min(c.Width(), static_cast<int>(std::ceil(x1)));
    const int ya = std::max(0, static_cast<int>(y0)), yb = std::min(c.Height(), static_cast<int>(std::ceil(y1)));
    if (xa >= xb || ya >= yb || x1 <= x0 || y1 <= y0) {
        return;
    }
    for (int y = ya; y < yb; ++y) {
        const float v = v0 + (v1 - v0) * ((y + 0.5f - y0) / (y1 - y0));
        const int vy = std::clamp(static_cast<int>(v * img.h), 0, img.h - 1);
        for (int x = xa; x < xb; ++x) {
            const float u = u0 + (u1 - u0) * ((x + 0.5f - x0) / (x1 - x0));
            const int ux = ((static_cast<int>(std::floor(u * img.w)) % img.w) + img.w) % img.w;
            const u32 px = img.px[static_cast<std::size_t>(vy) * img.w + ux];
            const u32 a = static_cast<u32>(((px >> 24) & 0xFF) * std::clamp(alpha, 0.0f, 1.0f));
            if (a > 0) {
                c.Blend(x, y, px | 0xFF000000u, static_cast<u8>(a));
            }
        }
    }
}

void Picture(Canvas& c, const Image& img, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, float alpha) {
    if (GpuSink* gpu = GpuFor(c)) {
        gpu->Picture(img, x0, y0, x1, y1, u0, v0, u1, v1, alpha);
    } else {
        BlitSoft(c, img, x0, y0, x1, y1, u0, v0, u1, v1, alpha);
    }
}

/// A soft disc: its middle `inner`, fading to `outer` at its edge.
void SoftDisc(Canvas& c, float cx, float cy, float r, u32 inner, u32 outer) {
    if (GpuSink* gpu = GpuFor(c)) {
        constexpr int kSides = 24;
        float xy[kSides * 6];
        u32 col[kSides * 3];
        for (int k = 0; k < kSides; ++k) {
            const float a0 = 6.2831853f * k / kSides, a1 = 6.2831853f * (k + 1) / kSides;
            xy[6 * k] = cx, xy[6 * k + 1] = cy;
            xy[6 * k + 2] = cx + r * std::cos(a0), xy[6 * k + 3] = cy + r * std::sin(a0);
            xy[6 * k + 4] = cx + r * std::cos(a1), xy[6 * k + 5] = cy + r * std::sin(a1);
            col[3 * k] = inner, col[3 * k + 1] = outer, col[3 * k + 2] = outer;
        }
        gpu->Triangles(xy, col, kSides * 3);
        return;
    }
    // (software: as the GPU's, each pixel once, its colour from the middle's to the edge's by its distance: no rings to see)
    if (r <= 0.5f) {
        return;
    }
    const int x0 = std::max(0, static_cast<int>(std::floor(cx - r))), x1 = std::min(c.Width(), static_cast<int>(cx + r + 1));
    const int y0 = std::max(0, static_cast<int>(std::floor(cy - r))), y1 = std::min(c.Height(), static_cast<int>(cy + r + 1));
    const float inv = 1.0f / r;
    for (int y = y0; y < y1; ++y) {
        const float dy = y + 0.5f - cy;
        for (int x = x0; x < x1; ++x) {
            const float dx = x + 0.5f - cx;
            const float t = std::sqrt(dx * dx + dy * dy) * inv;
            if (t < 1.0f) {
                c.Blend(x, y, MixColor(inner, outer, t), 255);
            }
        }
    }
}

/// A ribbon across the screen: its middle line a sine, `thick` tall, the colour strongest in its middle.
void Ribbon(Canvas& c, float base, float amplitude, float wavelength, float phase, float thick, u32 color) {
    const int W = c.Width();
    constexpr int kStep = 16;
    if (GpuSink* gpu = GpuFor(c)) {
        std::vector<float> xy;
        std::vector<u32> col;
        const u32 clear = WithAlpha(color, 0);
        for (int x = 0; x < W; x += kStep) {
            const float x1 = static_cast<float>(std::min(W, x + kStep));
            const float m0 = base + amplitude * std::sin(x / wavelength * 6.2831853f + phase);
            const float m1 = base + amplitude * std::sin(x1 / wavelength * 6.2831853f + phase);
            for (int half = 0; half < 2; ++half) {
                const float e = half == 0 ? -thick / 2 : thick / 2;
                const float pts[12] = {static_cast<float>(x), m0, x1, m1, x1, m1 + e, static_cast<float>(x), m0, x1, m1 + e,
                                       static_cast<float>(x), m0 + e};
                const u32 cs[6] = {color, color, clear, color, clear, clear};
                xy.insert(xy.end(), pts, pts + 12);
                col.insert(col.end(), cs, cs + 6);
            }
        }
        gpu->Triangles(xy.data(), col.data(), static_cast<int>(col.size()));
        return;
    }
    const u8 a = static_cast<u8>((color >> 24) & 0xFF);
    for (int x = 0; x < W; x += 4) {
        const float m = base + amplitude * std::sin(x / wavelength * 6.2831853f + phase);
        for (int k = -2; k <= 2; ++k) { // (five bands, faint at the edges)
            const float band = thick / 5.0f;
            const u8 ba = static_cast<u8>(a * (1.0f - std::abs(k) / 3.0f));
            c.FillRect(x, static_cast<int>(m + k * band - band / 2), 4, static_cast<int>(band + 1), WithAlpha(color, ba));
        }
    }
}

/// Where a picture of `w` x `h` goes on the screen, and which part of it, as `fit` says: cover (fills the screen, its sides
/// cut off), contain (all of it, bands left), stretch, or center (its own size). Its own shape is always kept but in stretch.
void Fit(const std::string& fit, float W, float H, float iw, float ih, float ax, float ay, float& x0, float& y0, float& x1, float& y1) {
    float w = W, h = H;
    if (fit == "contain" || fit == "cover") {
        const float s = fit == "cover" ? std::max(W / iw, H / ih) : std::min(W / iw, H / ih);
        w = iw * s, h = ih * s;
    } else if (fit == "center") {
        w = iw, h = ih;
    }
    x0 = (W - w) * ax, y0 = (H - h) * ay, x1 = x0 + w, y1 = y0 + h;
}

bool IsPicture(const std::string& name) {
    if (name.size() < 5) {
        return false;
    }
    std::string ext = name.substr(name.size() - 4);
    for (char& ch : ext) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return ext == ".jpg" || ext == ".png" || ext == ".gif" || (name.size() > 5 && name.substr(name.size() - 5) == ".jpeg");
}

/// A game's own background: <folder>/<key>/ (one of its pictures at random) or <folder>/<key>.jpg/.png/.gif; key its title
/// id, then its name. Empty when it has none.
std::string GamePicture(const std::string& folder, const StyleSelected& sel) {
    // (its name as the card takes it too: what the menu and the companion write a background under)
    std::string safe;
    for (const char c : sel.name) {
        if (static_cast<unsigned char>(c) >= 0x20 && std::strchr("\\/:*?\"<>|", c) == nullptr) {
            safe += c;
        }
    }
    while (!safe.empty() && (safe.back() == ' ' || safe.back() == '.')) {
        safe.pop_back();
    }
    for (const std::string& key : {sel.id, sel.name, safe == sel.name ? std::string{} : safe}) {
        if (key.empty()) {
            continue;
        }
        const std::string dir = folder + "/" + key;
        std::vector<std::string> files;
        ListFolders(dir, &files);
        std::vector<std::string> pictures;
        for (const std::string& f : files) {
            if (IsPicture(f)) {
                pictures.push_back(dir + "/" + f);
            }
        }
        if (!pictures.empty()) {
            return pictures[static_cast<std::size_t>(std::rand()) % pictures.size()];
        }
        for (const char* ext : {".jpg", ".png", ".gif", ".jpeg"}) {
            if (Exists(dir + ext)) {
                return dir + ext;
            }
        }
    }
    return {};
}

void DrawLayer(Canvas& c, const Style& style, StyleLayer& l, float time, float floor, const StyleSelected& sel) {
    const float W = static_cast<float>(c.Width()), H = static_cast<float>(c.Height());
    float alpha = l.alpha;
    if (l.pulse_period > 0.0f) {
        const float t = 0.5f + 0.5f * std::sin(time / l.pulse_period * 6.2831853f);
        alpha *= l.pulse_min + (l.pulse_max - l.pulse_min) * t;
    }
    if (l.type == "gradient") {
        const float y0 = l.from_floor ? floor : l.from * H, y1 = l.to_floor ? floor : l.to * H;
        if (y1 > y0) {
            FillGradientV(c, 0, static_cast<int>(y0), c.Width(), static_cast<int>(std::ceil(y1 - y0)), Faded(l.top, alpha),
                          Faded(l.bottom, alpha));
        }
    } else if (l.type == "image") {
        if (!l.loaded) {
            l.loaded = true;
            const std::string path = OnCard(style.folder + "/" + l.file);
            const bool gif = l.file.size() > 4 && (l.file.substr(l.file.size() - 4) == ".gif" || l.file.substr(l.file.size() - 4) == ".GIF");
            if (gif) {
                Images::LoadAnimation(path, l.frames, l.delays_ms, 1280);
                l.total_ms = 0;
                for (int d : l.delays_ms) {
                    l.total_ms += d;
                }
            } else {
                Image img;
                if (Images::LoadPicture(path, img, 1920)) {
                    l.frames.push_back(std::move(img));
                }
            }
        }
        if (l.frames.empty()) {
            return;
        }
        std::size_t frame = 0;
        if (l.frames.size() > 1 && l.total_ms > 0) {
            int at = static_cast<int>(std::fmod(time * 1000.0f, static_cast<float>(l.total_ms)));
            while (frame + 1 < l.frames.size() && at >= l.delays_ms[frame]) {
                at -= l.delays_ms[frame++];
            }
        }
        const Image& img = l.frames[frame];
        const float iw = static_cast<float>(img.w), ih = static_cast<float>(img.h);
        float x0 = 0, y0 = 0, x1 = W, y1 = H, u0 = 0, v0 = 0, u1 = 1, v1 = 1;
        if (l.fit == "tile") {
            u1 = W / iw, v1 = H / ih;
        } else {
            Fit(l.fit, W, H, iw, ih, l.x, l.y, x0, y0, x1, y1);
        }
        const float sx = l.scroll_x * time, sy = l.scroll_y * time;
        if (l.fit == "tile") {
            u0 -= sx / iw, u1 -= sx / iw, v0 -= sy / ih, v1 -= sy / ih;
        } else {
            const float ox = std::fmod(sx, W), oy = std::fmod(sy, H);
            x0 += ox, x1 += ox, y0 += oy, y1 += oy;
            if (ox != 0.0f || oy != 0.0f) {
                const float wx = ox > 0 ? -W : W, wy = oy > 0 ? -H : H;
                if (ox != 0.0f) {
                    Picture(c, img, x0 + wx, y0, x1 + wx, y1, u0, v0, u1, v1, alpha);
                }
                if (oy != 0.0f) {
                    Picture(c, img, x0, y0 + wy, x1, y1 + wy, u0, v0, u1, v1, alpha);
                }
                if (ox != 0.0f && oy != 0.0f) {
                    Picture(c, img, x0 + wx, y0 + wy, x1 + wx, y1 + wy, u0, v0, u1, v1, alpha);
                }
            }
        }
        Picture(c, img, x0, y0, x1, y1, u0, v0, u1, v1, alpha);
    } else if (l.type == "waves") {
        for (int k = 0; k < l.count; ++k) {
            const float phase = time * l.speed * (1.0f + 0.35f * k) + k * 1.7f;
            const float base = l.y * H + (k - (l.count - 1) / 2.0f) * l.thickness * 0.35f;
            Ribbon(c, base, l.amplitude * (1.0f - 0.18f * k), l.wavelength * (1.0f + 0.22f * k), phase, l.thickness,
                   Faded(l.color, alpha * (1.0f - 0.15f * k)));
        }
    } else if (l.type == "bubbles") {
        for (int k = 0; k < l.count; ++k) {
            const float size = l.size_min + (l.size_max - l.size_min) * Hash(l.seed, k);
            const float span = H + 2 * size;
            const float rise = std::fmod(Hash(l.seed, k + 101) * span + time * l.speed * (0.5f + Hash(l.seed, k + 7)), span);
            const float x = Hash(l.seed, k + 53) * W + std::sin(time * 0.5f + k) * size * 0.4f;
            const float y = H + size - rise;
            SoftDisc(c, x, y, size, Faded(l.color, alpha * 0.55f), Faded(l.color, alpha * 0.10f));
        }
    } else if (l.type == "particles") {
        for (int k = 0; k < l.count; ++k) {
            const float size = l.size_min + (l.size_max - l.size_min) * Hash(l.seed, k);
            const float x = std::fmod(Hash(l.seed, k + 11) * W + time * l.speed * (0.3f + Hash(l.seed, k + 3)), W);
            const float y = Hash(l.seed, k + 29) * H + std::sin(time * 0.7f + k) * 6.0f;
            const float twinkle = 0.5f + 0.5f * std::sin(time * (1.0f + Hash(l.seed, k + 5) * 2.0f) + k);
            SoftDisc(c, x, y, size, Faded(l.color, alpha * twinkle), Faded(l.color, 0.0f));
        }
    } else if (l.type == "selected") {
        // the selected game's own picture (a folder of them, one at random), else its cover; faded in when it changes
        const std::string key = sel.id + "|" + sel.name;
        if (key != l.shown_for) {
            l.shown_for = key;
            l.shown_at = time;
            l.frames.clear();
            l.delays_ms.clear();
            l.total_ms = 0;
            // (a folder of the style's own, or one of the card's)
            const std::string folder = l.images.empty() || l.images[0] == '/' ? l.images : style.folder + "/" + l.images;
            const std::string file = GamePicture(folder, sel);
            if (!file.empty()) {
                if (file.size() > 4 && (file.substr(file.size() - 4) == ".gif" || file.substr(file.size() - 4) == ".GIF")) {
                    Images::LoadAnimation(OnCard(file), l.frames, l.delays_ms, 1280);
                    for (int d : l.delays_ms) {
                        l.total_ms += d;
                    }
                } else {
                    Image img;
                    if (Images::LoadPicture(OnCard(file), img, 1920)) {
                        l.frames.push_back(std::move(img));
                    }
                }
            }
        }
        const Image* img = nullptr;
        if (!l.frames.empty()) {
            std::size_t frame = 0;
            if (l.frames.size() > 1 && l.total_ms > 0) {
                int at = static_cast<int>(std::fmod(time * 1000.0f, static_cast<float>(l.total_ms)));
                while (frame + 1 < l.frames.size() && at >= l.delays_ms[frame]) {
                    at -= l.delays_ms[frame++];
                }
            }
            img = &l.frames[frame];
        } else if (l.fallback == "cover" && sel.cover && !sel.cover->Empty()) {
            img = sel.cover;
        }
        if (img) {
            float x0, y0, x1, y1;
            Fit(l.fit, W, H, static_cast<float>(img->w), static_cast<float>(img->h), l.x, l.y, x0, y0, x1, y1);
            const float drift = l.speed > 0 ? std::sin(time * 0.15f * l.speed) * W * 0.015f : 0.0f;
            const float fade = std::min(1.0f, (time - l.shown_at) / 0.4f);
            Picture(c, *img, x0 + drift, y0, x1 + drift, y1, 0, 0, 1, 1, alpha * fade);
        }
    } else if (l.type == "shapes") {
        // soft shapes drifting and turning slowly: squares, diamonds, circles
        for (int k = 0; k < l.count; ++k) {
            const float size = l.size_min + (l.size_max - l.size_min) * Hash(l.seed, k);
            const float x = std::fmod(Hash(l.seed, k + 11) * (W + 2 * size) + time * l.speed * (0.4f + Hash(l.seed, k + 3)), W + 2 * size) - size;
            const float y = Hash(l.seed, k + 29) * H + std::sin(time * 0.4f + k) * 14.0f;
            const float turn = time * 0.2f * (Hash(l.seed, k + 7) - 0.5f) + k;
            const int kind = k % 3;
            const u32 col = Faded(l.color, alpha * (0.5f + 0.5f * Hash(l.seed, k + 17)));
            if (kind == 2) {
                SoftDisc(c, x, y, size / 2, col, col);
                continue;
            }
            const float r = size / 2 * (kind == 1 ? 1.2f : 1.0f);
            const float a0 = turn + (kind == 1 ? 0.785398f : 0.0f);
            float pts[12];
            float cx[4], cy[4];
            for (int v = 0; v < 4; ++v) {
                cx[v] = x + r * std::cos(a0 + v * 1.5707963f);
                cy[v] = y + r * std::sin(a0 + v * 1.5707963f);
            }
            if (GpuSink* gpu = GpuFor(c)) {
                const float quad[12] = {cx[0], cy[0], cx[1], cy[1], cx[2], cy[2], cx[0], cy[0], cx[2], cy[2], cx[3], cy[3]};
                std::copy(quad, quad + 12, pts);
                const u32 cols[6] = {col, col, col, col, col, col};
                gpu->Triangles(pts, cols, 6);
            } else {
                FillDisc(c, x, y, r * 0.85f, col);
            }
        }
    } else if (l.type == "checker") {
        // squares of two colours, moving (color and top: the two; size; scroll)
        const float size = std::max(4.0f, l.size_min);
        const float ox = std::fmod(l.scroll_x * time, size * 2), oy = std::fmod(l.scroll_y * time, size * 2);
        const u32 a = Faded(l.color, alpha), b = Faded(l.top, alpha);
        std::vector<float> xy;
        std::vector<u32> col;
        for (float y = -size * 2 + oy; y < H; y += size) {
            for (float x = -size * 2 + ox; x < W; x += size) {
                const int cell = static_cast<int>(std::floor((x - ox) / size)) + static_cast<int>(std::floor((y - oy) / size));
                const u32 cc = (cell & 1) ? a : b;
                if (GpuFor(c)) {
                    const float pts[12] = {x, y, x + size, y, x + size, y + size, x, y, x + size, y + size, x, y + size};
                    xy.insert(xy.end(), pts, pts + 12);
                    col.insert(col.end(), 6, cc);
                } else {
                    c.FillRect(static_cast<int>(x), static_cast<int>(y), static_cast<int>(size) + 1, static_cast<int>(size) + 1, cc);
                }
            }
        }
        if (GpuSink* gpu = GpuFor(c)) {
            gpu->Triangles(xy.data(), col.data(), static_cast<int>(col.size()));
        }
    } else if (l.type == "scanlines") {
        // a thin line every few pixels, over everything under it (an old screen's)
        const float gap = std::max(2.0f, l.size_min);
        const u32 cc = Faded(l.color, alpha);
        if (GpuSink* gpu = GpuFor(c)) {
            std::vector<float> xy;
            std::vector<u32> col;
            for (float y = 0; y < H; y += gap) {
                const float pts[12] = {0, y, W, y, W, y + 1, 0, y, W, y + 1, 0, y + 1};
                xy.insert(xy.end(), pts, pts + 12);
                col.insert(col.end(), 6, cc);
            }
            gpu->Triangles(xy.data(), col.data(), static_cast<int>(col.size()));
        } else {
            for (float y = 0; y < H; y += gap) {
                c.FillRect(0, static_cast<int>(y), c.Width(), 1, cc);
            }
        }
    } else if (l.type == "grid") {
        // lines across and down, a square's size apart, moving (color, size, line, scroll)
        const float size = std::max(6.0f, l.size_min), lw = std::max(1.0f, l.line);
        const float ox = std::fmod(l.scroll_x * time, size), oy = std::fmod(l.scroll_y * time, size);
        const u32 cc = Faded(l.color, alpha);
        std::vector<float> xy;
        std::vector<u32> col;
        const auto rect = [&](float x, float y, float w, float h) {
            if (GpuFor(c)) {
                const float pts[12] = {x, y, x + w, y, x + w, y + h, x, y, x + w, y + h, x, y + h};
                xy.insert(xy.end(), pts, pts + 12);
                col.insert(col.end(), 6, cc);
            } else {
                FillGradientV(c, static_cast<int>(x), static_cast<int>(y), std::max(1, static_cast<int>(w)), std::max(1, static_cast<int>(h)), cc, cc);
            }
        };
        for (float y = oy - size; y < H; y += size) {
            rect(0, y, W, lw);
        }
        for (float x = ox - size; x < W; x += size) {
            rect(x, 0, lw, H);
        }
        if (GpuSink* gpu = GpuFor(c)) {
            gpu->Triangles(xy.data(), col.data(), static_cast<int>(col.size()));
        }
    } else if (l.type == "bar") {
        // a band across the bottom (or top) whose edge is level in the middle and rises towards the sides: top, bottom (its
        // colours), from (its edge, down the screen, 0..1), amplitude (how far the sides rise, pixels; negative: they sink),
        // flat (the level share of the width), color and line (its edge's line), y < 0.5: it hangs from the top
        const bool from_top = l.y < 0.5f && l.from < 0.5f;
        const float base = l.from * H, rise = l.amplitude, half = W / 2, level = half * l.flat;
        const auto edge = [&](float x) {
            const float d = std::abs(x - half);
            if (d <= level) {
                return base;
            }
            const float t = std::min(1.0f, (d - level) / std::max(1.0f, half - level));
            const float s = t * t * (3.0f - 2.0f * t);
            return from_top ? base + rise * s : base - rise * s;
        };
        const u32 top = Faded(l.top, alpha), bottom = Faded(l.bottom, alpha), line = Faded(l.color, alpha);
        const float step = 8.0f, lw = l.line;
        if (GpuSink* gpu = GpuFor(c)) {
            std::vector<float> xy;
            std::vector<u32> col;
            for (float x = 0; x < W; x += step) {
                const float x1 = std::min(W, x + step), e0 = edge(x), e1 = edge(x1);
                const float far = from_top ? 0.0f : H;
                const float pts[12] = {x, e0, x1, e1, x1, far, x, e0, x1, far, x, far};
                const u32 cs[6] = {top, top, bottom, top, bottom, bottom};
                xy.insert(xy.end(), pts, pts + 12);
                col.insert(col.end(), cs, cs + 6);
                if (lw > 0.0f) {
                    const float h = from_top ? lw : -lw;
                    const float lp[12] = {x, e0, x1, e1, x1, e1 + h, x, e0, x1, e1 + h, x, e0 + h};
                    xy.insert(xy.end(), lp, lp + 12);
                    col.insert(col.end(), 6, line);
                }
            }
            gpu->Triangles(xy.data(), col.data(), static_cast<int>(col.size()));
        } else {
            for (float x = 0; x < W; x += 2.0f) {
                const float e = edge(x);
                if (from_top) {
                    FillGradientV(c, static_cast<int>(x), 0, 2, static_cast<int>(e), bottom, top);
                    if (lw > 0.0f) {
                        FillGradientV(c, static_cast<int>(x), static_cast<int>(e), 2, std::max(1, static_cast<int>(lw)), line, line);
                    }
                } else {
                    FillGradientV(c, static_cast<int>(x), static_cast<int>(e), 2, static_cast<int>(H - e) + 1, top, bottom);
                    if (lw > 0.0f) {
                        FillGradientV(c, static_cast<int>(x), static_cast<int>(e - lw), 2, std::max(1, static_cast<int>(lw)), line, line);
                    }
                }
            }
        }
    } else if (l.type == "glow") {
        SoftDisc(c, l.x * W, l.y * H, l.radius, Faded(l.color, alpha), Faded(l.color, 0.0f));
    }
}

} // namespace

// ---------------------------------------------------------------------------------------------- styles

namespace {
using u64 = std::uint64_t;

std::string LowerAscii(std::string s) {
    for (char& ch : s) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return s;
}

// A style of the card read from its folder: its style.json (with the user's look of it, if any) and its layout (its own
// file, or a built-in's).
void ReadStyleFolder(const std::string& folder, Style& s, const StyleLook* look = nullptr) {
    s.folder = folder;
    const std::string json = ReadText(folder + "/style.json");
    if (json.empty()) {
        s.problem = "no style.json in " + folder;
        return;
    }
    s.json = json; // (kept, to be read again with another look: ApplyLook)
    if (ParseStyle(json, s, look)) {
        if (s.layout_name.rfind("builtin:", 0) == 0) {
            if (const BuiltinStyle* b = Builtin(s.layout_name.substr(8))) {
                s.layout_source = b->layout;
            } else {
                s.problem = "unknown built-in layout: " + s.layout_name;
            }
        } else {
            s.layout_source = ReadText(folder + "/" + s.layout_name);
            if (s.layout_source.empty()) {
                s.problem = "missing layout file: " + s.layout_name;
            }
        }
    }
}

std::string CardForm(std::string path) {
    if (path.rfind("sdmc:", 0) == 0) {
        path.erase(0, 5);
    }
    while (path.size() > 1 && path.back() == '/') {
        path.pop_back();
    }
    return path;
}

std::string Leaf(const std::string& path) {
    const std::size_t at = path.rfind('/');
    return at == std::string::npos ? path : path.substr(at + 1);
}

bool EndsZip(const std::string& name) {
    return name.size() > 4 && LowerAscii(name.substr(name.size() - 4)) == ".zip";
}

u32 Le32(const unsigned char* p) {
    return p[0] | p[1] << 8 | p[2] << 16 | static_cast<u32>(p[3]) << 24;
}
unsigned Le16(const unsigned char* p) {
    return p[0] | p[1] << 8;
}

// A style kept as a .zip (as the companion makes and shares them): unpacked once into the card's cache, again when the zip
// changes (its size and date). Its style.json at its root, or in the one folder it holds. "" when it can't be read.
std::string UnpackStyleZip(const std::string& zip, std::string& why) {
    struct stat st {};
    if (stat(OnCard(zip).c_str(), &st) != 0 || st.st_size < 22 || st.st_size > (64 << 20)) {
        why = "can't read " + zip;
        return {};
    }
    std::string name = Leaf(zip);
    name.resize(name.size() - 4);
    for (char& ch : name) {
        if (!std::isalnum(static_cast<unsigned char>(ch)) && ch != '-' && ch != '_' && ch != ' ' && ch != '.') {
            ch = '_';
        }
    }
    const std::string out = "/nx2-flow/cache/styles/" + name;
    const std::string stamp = std::to_string(static_cast<long long>(st.st_size)) + " " + std::to_string(static_cast<long long>(st.st_mtime)) + " " + zip;
    if (ReadText(out + "/.zip") == stamp) {
        return out;
    }
    std::vector<unsigned char> z(static_cast<std::size_t>(st.st_size));
    if (std::FILE* f = std::fopen(OnCard(zip).c_str(), "rb")) {
        const bool read = std::fread(z.data(), 1, z.size(), f) == z.size();
        std::fclose(f);
        if (!read) {
            why = "can't read " + zip;
            return {};
        }
    }
    // the central directory, from the record that ends the file
    std::size_t end = std::string::npos;
    for (std::size_t k = z.size() - 22 + 1; k-- > 0 && z.size() - k < 22 + 65536;) {
        if (Le32(&z[k]) == 0x06054b50u) {
            end = k;
            break;
        }
    }
    if (end == std::string::npos) {
        why = zip + " isn't a zip";
        return {};
    }
    const unsigned entries = Le16(&z[end + 10]);
    std::size_t at = Le32(&z[end + 16]);
    struct Entry {
        std::string name;
        std::vector<unsigned char> data;
    };
    std::vector<Entry> files;
    std::size_t total = 0;
    for (unsigned e = 0; e < entries; ++e) {
        if (at + 46 > z.size() || Le32(&z[at]) != 0x02014b50u) {
            why = zip + ": damaged";
            return {};
        }
        const unsigned method = Le16(&z[at + 10]);
        const u32 csize = Le32(&z[at + 20]), usize = Le32(&z[at + 24]);
        const unsigned nlen = Le16(&z[at + 28]), xlen = Le16(&z[at + 30]), clen = Le16(&z[at + 32]);
        const u32 local = Le32(&z[at + 42]);
        if (at + 46 + nlen > z.size()) {
            why = zip + ": damaged";
            return {};
        }
        std::string fname(reinterpret_cast<const char*>(&z[at + 46]), nlen);
        at += 46 + static_cast<std::size_t>(nlen) + xlen + clen;
        if (fname.empty() || fname.back() == '/') {
            continue; // (a folder)
        }
        std::replace(fname.begin(), fname.end(), '\\', '/');
        if (fname[0] == '/' || fname.find("..") != std::string::npos || fname.find(':') != std::string::npos) {
            continue; // (never written outside its folder)
        }
        total += usize;
        if (usize > (32u << 20) || total > (128u << 20)) {
            why = zip + ": too big for a style";
            return {};
        }
        if (static_cast<u64>(local) + 30 > z.size() || Le32(&z[local]) != 0x04034b50u) {
            why = zip + ": damaged";
            return {};
        }
        const std::size_t from = local + 30 + Le16(&z[local + 26]) + Le16(&z[local + 28]);
        if (static_cast<u64>(from) + csize > z.size()) {
            why = zip + ": damaged";
            return {};
        }
        Entry ent{fname, {}};
        if (method == 0) {
            ent.data.assign(z.begin() + static_cast<long>(from), z.begin() + static_cast<long>(from + csize));
        } else if (method == 8) {
#if NX2_HAVE_ZLIB
            ent.data.resize(usize);
            z_stream s{};
            if (inflateInit2(&s, -MAX_WBITS) != Z_OK) {
                why = zip + ": can't unpack";
                return {};
            }
            s.next_in = &z[from];
            s.avail_in = csize;
            s.next_out = ent.data.data();
            s.avail_out = usize;
            const int rc = inflate(&s, Z_FINISH);
            inflateEnd(&s);
            if (rc != Z_STREAM_END || s.total_out != usize) {
                why = zip + ": damaged (" + fname + ")";
                return {};
            }
#else
            why = zip + ": packed, and this build reads only stored zips";
            return {};
#endif
        } else {
            why = zip + ": packed in a way not read (" + std::to_string(method) + ")";
            return {};
        }
        files.push_back(std::move(ent));
    }
    // its root: where its style.json is (at the top, or in the one folder that holds it)
    std::string top;
    std::size_t depth = std::string::npos;
    for (const Entry& f : files) {
        if (Leaf(f.name) == "style.json") {
            const std::size_t d = static_cast<std::size_t>(std::count(f.name.begin(), f.name.end(), '/'));
            if (d < depth) {
                depth = d;
                top = f.name.substr(0, f.name.size() - 10);
            }
        }
    }
    if (depth == std::string::npos) {
        why = zip + ": no style.json in it";
        return {};
    }
    for (const Entry& f : files) {
        if (f.name.compare(0, top.size(), top) != 0) {
            continue;
        }
        const std::string to = out + "/" + f.name.substr(top.size());
        MakeFolders(to.substr(0, to.rfind('/')));
        std::FILE* o = std::fopen(OnCard(to).c_str(), "wb");
        const bool ok = o && std::fwrite(f.data.data(), 1, f.data.size(), o) == f.data.size();
        if (o) {
            std::fclose(o);
        }
        if (!ok) {
            why = "can't write " + to;
            return {};
        }
    }
    WriteText(out + "/.zip", stamp);
    return out;
}
} // namespace

std::vector<Style> LoadStyles() {
    std::vector<Style> out;
    const std::map<std::string, StyleLook> looks = LoadLooks();
    const auto look_of = [&](const std::string& id) -> const StyleLook* {
        const auto it = looks.find(id);
        return it != looks.end() && !it->second.Empty() ? &it->second : nullptr;
    };
    for (const BuiltinStyle& b : kBuiltinStyles) {
        Style s;
        s.id = b.id;
        s.builtin = true;
        std::string json = b.json;
        s.layout_source = b.layout;
#ifndef __SWITCH__
        // (the PC's previews: the built-ins read from a folder of styles/ as they are now, NX2_STYLES_DIR, not as built in)
        if (const char* dir = std::getenv("NX2_STYLES_DIR")) {
            const auto slurp = [](const std::string& path) {
                std::string text;
                if (std::FILE* f = std::fopen(path.c_str(), "rb")) {
                    char buf[4096];
                    for (std::size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) {
                        text.append(buf, n);
                    }
                    std::fclose(f);
                }
                return text;
            };
            if (std::string j = slurp(std::string{dir} + "/" + b.id + "/style.json"); !j.empty()) {
                json = j;
            }
            if (std::string l = slurp(std::string{dir} + "/" + b.id + "/layout.js"); !l.empty()) {
                s.layout_source = l;
            }
        }
#endif
        s.json = json;
        ParseStyle(json, s, look_of(s.id));
        out.push_back(std::move(s));
    }
    std::vector<std::string> files;
    std::vector<std::string> folders = ListFolders(kStyles, &files);
    for (const std::string& f : files) {
        if (EndsZip(f)) {
            folders.push_back(f); // (a style kept as a .zip: unpacked into the cache, then read as a folder)
        }
    }
    std::sort(folders.begin(), folders.end());
    for (const std::string& id : folders) {
        const std::string at = std::string{kStyles} + "/" + id;
        Style s;
        s.id = id;
        s.origin = at;
        if (EndsZip(id)) {
            s.id = id.substr(0, id.size() - 4);
        }
        // (the same id as a built-in: the card's is a copy that stands beside it, under its folder's name; its look is its own)
        bool twin = false;
        for (const Style& other : out) {
            twin = twin || other.id == s.id;
        }
        const StyleLook* look = look_of(twin ? s.id + " (card)" : s.id);
        if (EndsZip(id)) {
            std::string why;
            const std::string folder = UnpackStyleZip(at, why);
            if (folder.empty()) {
                continue; // (a zip that isn't a style: not listed)
            }
            ReadStyleFolder(folder, s, look);
        } else {
            if (!Exists(at + "/style.json")) {
                continue;
            }
            ReadStyleFolder(at, s, look);
        }
        if (twin) {
            s.id += " (card)";
        }
        out.push_back(std::move(s));
    }
    return out;
}

int FindStyle(const std::vector<Style>& styles, const std::string& wanted) {
    if (wanted.empty()) {
        return -1;
    }
    const std::string want = LowerAscii(CardForm(wanted));
    const std::string want_leaf = LowerAscii(Leaf(CardForm(wanted)));
    const std::string bare = EndsZip(want_leaf) ? want_leaf.substr(0, want_leaf.size() - 4) : want_leaf;
    for (int pass = 0; pass < 3; ++pass) {
        for (std::size_t k = 0; k < styles.size(); ++k) {
            const Style& s = styles[k];
            const bool hit = pass == 0   ? LowerAscii(s.origin) == want || LowerAscii(s.id) == want
                             : pass == 1 ? LowerAscii(s.name) == want || LowerAscii(s.id) == bare
                                         : LowerAscii(Leaf(s.origin)) == want_leaf;
            if (hit) {
                return static_cast<int>(k);
            }
        }
    }
    return -1;
}

bool LoadStyleAt(const std::string& wanted, Style& s, std::string& why) {
    const std::string path = CardForm(wanted);
    if (path.empty() || path[0] != '/') {
        why = "no style named " + wanted;
        return false;
    }
    s.origin = path;
    s.id = Leaf(path);
    std::string folder = path;
    if (EndsZip(path)) {
        s.id.resize(s.id.size() - 4);
        folder = UnpackStyleZip(path, why);
        if (folder.empty()) {
            return false;
        }
    } else if (IsFolder(path + "/style.json") || !Exists(path + "/style.json")) {
        why = "no style.json in " + path;
        return false;
    }
    const std::map<std::string, StyleLook> looks = LoadLooks();
    const auto it = looks.find(s.id);
    ReadStyleFolder(folder, s, it != looks.end() && !it->second.Empty() ? &it->second : nullptr);
    if (!s.problem.empty()) {
        why = s.problem;
        return false;
    }
    return true;
}

bool CopyStyle(const Style& style, std::string& to, std::string& error) {
    const BuiltinStyle* b = style.builtin ? Builtin(style.id) : nullptr;
    if (!b) {
        error = "Custom styles are already in /nx2-flow/styles/";
        return false;
    }
    MakeFolders(kStyles);
    for (int n = 1;; ++n) {
        to = std::string{kStyles} + "/" + style.id + (n == 1 ? "-copy" : "-copy" + std::to_string(n));
        if (!Exists(to)) {
            break;
        }
    }
    MakeFolders(to);
    // (its style.json as it is, less "native": the copy is drawn by its layout.js whatever draws the menu)
    std::string json = b->json;
    if (const std::size_t at = json.find("\"native\""); at != std::string::npos) {
        const std::size_t end = json.find('\n', at);
        json.erase(at, end == std::string::npos ? std::string::npos : end - at + 1);
    }
    if (!WriteText(to + "/style.json", json) || !WriteText(to + "/layout.js", b->layout)) {
        error = "Could not write to SD card";
        return false;
    }
    return true;
}

namespace {
constexpr const char* kLooks = "/nx2-flow/style-looks.json";

std::string Hex(u32 c) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "#%02X%02X%02X", c & 0xFF, (c >> 8) & 0xFF, (c >> 16) & 0xFF);
    std::string out = buf;
    if ((c >> 24) != 0xFF) {
        std::snprintf(buf, sizeof buf, "%02X", (c >> 24) & 0xFF);
        out += buf;
    }
    return out;
}

std::string Quoted(const std::string& text) {
    std::string out = "\"";
    for (const char ch : text) {
        if (ch == '"' || ch == '\\') {
            out += '\\';
        }
        if (static_cast<unsigned char>(ch) >= 0x20) {
            out += ch;
        }
    }
    return out + "\"";
}
} // namespace

std::map<std::string, StyleLook> LoadLooks() {
    std::map<std::string, StyleLook> out;
    const std::string text = ReadText(kLooks);
    if (text.empty()) {
        return out;
    }
    JSRuntime* rt = JS_NewRuntime();
    JSContext* ctx = JS_NewContext(rt);
    JSValue root = JS_ParseJSON(ctx, text.data(), text.size(), "style-looks.json");
    if (JS_IsObject(root)) {
        JSPropertyEnum* props = nullptr;
        uint32_t count = 0;
        if (JS_GetOwnPropertyNames(ctx, &props, &count, root, JS_GPN_STRING_MASK | JS_GPN_ENUM_ONLY) == 0) {
            for (uint32_t k = 0; k < count && k < 512; ++k) {
                const char* id = JS_AtomToCString(ctx, props[k].atom);
                JSValue e = JS_GetProperty(ctx, root, props[k].atom);
                if (id && JS_IsObject(e)) {
                    const Reader r{ctx, e};
                    StyleLook look;
                    JSValue colors = r.Get("colors");
                    if (JS_IsObject(colors)) {
                        JSPropertyEnum* cp = nullptr;
                        uint32_t cn = 0;
                        if (JS_GetOwnPropertyNames(ctx, &cp, &cn, colors, JS_GPN_STRING_MASK | JS_GPN_ENUM_ONLY) == 0) {
                            for (uint32_t j = 0; j < cn && j < 48; ++j) {
                                const char* name = JS_AtomToCString(ctx, cp[j].atom);
                                JSValue v = JS_GetProperty(ctx, colors, cp[j].atom);
                                const u32 c = ParseColor(ctx, v, 0u);
                                if (name && c != 0u) {
                                    look.colors[name] = c;
                                }
                                JS_FreeValue(ctx, v);
                                JS_FreeCString(ctx, name);
                            }
                            JS_FreePropertyEnum(ctx, cp, cn);
                        }
                    }
                    JS_FreeValue(ctx, colors);
                    look.font = r.Str("font");
                    look.text_size = static_cast<float>(r.Num("textSize", 0));
                    look.shadow = r.Str("shadow");
                    if (JSValue gl = r.Get("glass"); JS_IsObject(gl)) {
                        const Reader g{ctx, gl};
                        look.glass = g.Bool("on", true) ? "on" : "off";
                        if (JSValue on = g.Get("on"); JS_IsUndefined(on)) {
                            look.glass.clear(); // (only its blur or tint said)
                        } else {
                            JS_FreeValue(ctx, on);
                        }
                        look.glass_blur = static_cast<float>(g.Num("blur", -1));
                        look.glass_tint = g.Color("tint", 0u);
                        JS_FreeValue(ctx, gl);
                    } else if (JS_IsBool(gl)) {
                        look.glass = JS_ToBool(ctx, gl) ? "on" : "off";
                    } else {
                        JS_FreeValue(ctx, gl);
                    }
                    out[id] = std::move(look);
                }
                JS_FreeValue(ctx, e);
                JS_FreeCString(ctx, id);
            }
            JS_FreePropertyEnum(ctx, props, count);
        }
    }
    JS_FreeValue(ctx, root);
    JS_FreeContext(ctx);
    JS_FreeRuntime(rt);
    return out;
}

bool SaveLooks(const std::map<std::string, StyleLook>& looks) {
    std::string out = "{\n";
    bool first = true;
    for (const auto& [id, look] : looks) {
        if (look.Empty()) {
            continue;
        }
        out += std::string{first ? "" : ",\n"} + "  " + Quoted(id) + ": {";
        first = false;
        std::string inner;
        const auto add = [&](const std::string& part) { inner += (inner.empty() ? "" : ", ") + part; };
        if (!look.colors.empty()) {
            std::string c;
            for (const auto& [name, color] : look.colors) {
                c += (c.empty() ? "" : ", ") + Quoted(name) + ": " + Quoted(Hex(color));
            }
            add("\"colors\": {" + c + "}");
        }
        if (!look.font.empty()) {
            add("\"font\": " + Quoted(look.font));
        }
        if (look.text_size > 0) {
            char buf[32];
            std::snprintf(buf, sizeof buf, "%.2f", look.text_size);
            add(std::string{"\"textSize\": "} + buf);
        }
        if (!look.shadow.empty()) {
            add("\"shadow\": " + Quoted(look.shadow));
        }
        if (!look.glass.empty() || look.glass_blur >= 0 || look.glass_tint) {
            std::string g;
            if (!look.glass.empty()) {
                g += std::string{"\"on\": "} + (look.glass == "on" ? "true" : "false");
            }
            if (look.glass_blur >= 0) {
                g += std::string{g.empty() ? "" : ", "} + "\"blur\": " + std::to_string(static_cast<int>(look.glass_blur));
            }
            if (look.glass_tint) {
                g += std::string{g.empty() ? "" : ", "} + "\"tint\": " + Quoted(Hex(look.glass_tint));
            }
            add("\"glass\": {" + g + "}");
        }
        out += inner + "}";
    }
    out += first ? "}\n" : "\n}\n";
    return WriteText(kLooks, out);
}

void ApplyLook(Style& style, const StyleLook& look) {
    if (style.json.empty()) {
        return;
    }
    Style fresh;
    fresh.id = style.id;
    fresh.builtin = style.builtin;
    fresh.folder = style.folder;
    fresh.origin = style.origin;
    fresh.json = style.json;
    ParseStyle(style.json, fresh, look.Empty() ? nullptr : &look);
    fresh.layout_source = style.layout_source;
    if (fresh.problem.empty()) {
        fresh.problem = style.problem;
    }
    style = std::move(fresh);
}

u32 StyleColor(const Style& style, const std::string& name) {
    if (const auto it = style.palette.find(name); it != style.palette.end()) {
        return it->second;
    }
    if (const auto it = style.colors.find(name == "panel" ? std::string{"surface"} : name); it != style.colors.end()) {
        return it->second;
    }
    return 0xFF000000u;
}

void ApplyStyleColors(const Style& style) {
    for (const auto& [role, color] : style.colors) {
        if (u32* slot = ColorRole(role)) {
            *slot = color;
        }
    }
}

const Image* LaunchPicture(Style& style, const StyleSelected& sel, float time) {
    StyleLaunch& L = style.launch;
    const std::string key = sel.id + "|" + sel.name;
    if (key != L.shown_for) {
        L.shown_for = key;
        L.frames.clear();
        L.delays_ms.clear();
        L.total_ms = 0;
        const std::string folder = L.images.empty() || L.images[0] == '/' ? L.images : style.folder + "/" + L.images;
        const std::string file = GamePicture(folder, sel);
        if (!file.empty()) {
            if (file.size() > 4 && (file.substr(file.size() - 4) == ".gif" || file.substr(file.size() - 4) == ".GIF")) {
                Images::LoadAnimation(OnCard(file), L.frames, L.delays_ms, 1280);
                for (int d : L.delays_ms) {
                    L.total_ms += d;
                }
            } else {
                Image img;
                if (Images::LoadPicture(OnCard(file), img, 1920)) {
                    L.frames.push_back(std::move(img));
                }
            }
        }
    }
    if (L.frames.empty()) {
        return nullptr;
    }
    std::size_t frame = 0;
    if (L.frames.size() > 1 && L.total_ms > 0) {
        int at = static_cast<int>(std::fmod(time * 1000.0f, static_cast<float>(L.total_ms)));
        while (frame + 1 < L.frames.size() && at >= L.delays_ms[frame]) {
            at -= L.delays_ms[frame++];
        }
    }
    return &L.frames[frame];
}

void DrawFitted(Canvas& c, const Image& img, float x0, float y0, float x1, float y1, float alpha, bool cover) {
    if (img.Empty() || x1 <= x0 || y1 <= y0) {
        return;
    }
    const float rw = x1 - x0, rh = y1 - y0, ia = static_cast<float>(img.w) / img.h, ra = rw / rh;
    if (cover) {
        // (the middle of the picture, as much of it as has the rectangle's shape)
        float u0 = 0, u1 = 1, v0 = 0, v1 = 1;
        if (ia > ra) {
            const float keep = ra / ia;
            u0 = (1 - keep) / 2, u1 = 1 - u0;
        } else {
            const float keep = ia / ra;
            v0 = (1 - keep) / 2, v1 = 1 - v0;
        }
        Picture(c, img, x0, y0, x1, y1, u0, v0, u1, v1, alpha);
        return;
    }
    float w = rw, h = rh;
    if (ia > ra) {
        h = rw / ia;
    } else {
        w = rh * ia;
    }
    const float cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
    Picture(c, img, cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2, 0, 0, 1, 1, alpha);
}

void DrawSoftDisc(Canvas& c, float cx, float cy, float r, u32 inner, u32 outer) {
    SoftDisc(c, cx, cy, r, inner, outer);
}

void DrawLayerAlone(Canvas& c, StyleLayer& layer, float time) {
    static Style none;
    DrawLayer(c, none, layer, time, static_cast<float>(c.Height()), {});
}

bool DrawStyleBackground(Canvas& c, Style& style, float time, float floor, const StyleSelected& selected) {
    if (style.background.empty()) {
        return false;
    }
    for (StyleLayer& l : style.background) {
        DrawLayer(c, style, l, time, floor, selected);
    }
    return true;
}

const Image* StylePicture(Style& style, const std::string& file, Image& img, bool& loaded) {
    if (file.empty()) {
        return nullptr;
    }
    if (!loaded) {
        loaded = true;
        Images::LoadPicture(OnCard(style.folder + "/" + file), img, 512);
    }
    return img.Empty() ? nullptr : &img;
}

const Image* StyleCursor(Style& style) {
    if (style.cursor_file.empty()) {
        return nullptr;
    }
    if (!style.cursor_loaded) {
        style.cursor_loaded = true;
        Images::LoadPicture(OnCard(style.folder + "/" + style.cursor_file), style.cursor, 256);
    }
    return style.cursor.Empty() ? nullptr : &style.cursor;
}

// ---------------------------------------------------------------------------------------------- layout.js

struct StyleScript::Impl {
    JSRuntime* rt{};
    JSContext* ctx{};
    JSValue layout{JS_UNDEFINED};
    std::chrono::steady_clock::time_point deadline;
};

namespace {
int Interrupt(JSContext*, void* opaque) {
    // (the deadline of the call under way)
    return std::chrono::steady_clock::now() > *static_cast<std::chrono::steady_clock::time_point*>(opaque) ? 1 : 0;
}

std::string ExceptionText(JSContext* ctx) {
    JSValue e = JS_GetException(ctx);
    const char* s = JS_ToCString(ctx, e);
    std::string out = s ? s : "an error";
    JS_FreeCString(ctx, s);
    JSValue stack = JS_GetPropertyStr(ctx, e, "stack");
    if (JS_IsString(stack)) {
        const char* st = JS_ToCString(ctx, stack);
        if (st && *st) {
            out += " (" + std::string{st} + ")";
        }
        JS_FreeCString(ctx, st);
    }
    JS_FreeValue(ctx, stack);
    JS_FreeValue(ctx, e);
    for (char& ch : out) {
        if (ch == '\n') {
            ch = ' ';
        }
    }
    return out;
}
} // namespace

StyleScript::StyleScript() : impl(std::make_unique<Impl>()) {}
StyleScript::~StyleScript() { Unload(); }

void StyleScript::Unload() {
    if (impl->ctx) {
        JS_FreeValue(impl->ctx, impl->layout);
        JS_FreeContext(impl->ctx);
    }
    if (impl->rt) {
        JS_FreeRuntime(impl->rt);
    }
    impl->layout = JS_UNDEFINED;
    impl->ctx = nullptr;
    impl->rt = nullptr;
    loaded.clear();
}

bool StyleScript::Load(const Style& style, std::string& error) {
    Unload();
    impl->rt = JS_NewRuntime();
    JS_SetMemoryLimit(impl->rt, 32u << 20);
    JS_SetMaxStackSize(impl->rt, 256u << 10);
    JS_SetInterruptHandler(impl->rt, Interrupt, &impl->deadline);
    impl->ctx = JS_NewContext(impl->rt);
    impl->deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
    const std::string name = style.builtin ? style.id + "/layout.js" : style.folder + "/" + style.layout_name;
    JSValue r = JS_Eval(impl->ctx, style.layout_source.c_str(), style.layout_source.size(), name.c_str(), JS_EVAL_TYPE_GLOBAL);
    if (JS_IsException(r)) {
        error = name + ": " + ExceptionText(impl->ctx);
        Unload();
        return false;
    }
    JS_FreeValue(impl->ctx, r);
    JSValue global = JS_GetGlobalObject(impl->ctx);
    impl->layout = JS_GetPropertyStr(impl->ctx, global, "layout");
    JS_FreeValue(impl->ctx, global);
    if (!JS_IsFunction(impl->ctx, impl->layout)) {
        error = name + ": missing layout(ctx) function";
        Unload();
        return false;
    }
    loaded = style.id;
    return true;
}

bool StyleScript::Layout(const LayoutInput& in, std::vector<LayoutItem>& out, std::string& error) {
    out.clear();
    if (!impl->ctx) {
        error = "no layout script loaded";
        return false;
    }
    JSContext* ctx = impl->ctx;
    JSValue arg = JS_NewObject(ctx);
    const auto num = [&](const char* key, double v) { JS_SetPropertyStr(ctx, arg, key, JS_NewFloat64(ctx, v)); };
    num("count", in.count);
    num("position", in.position);
    num("selected", in.selected);
    num("time", in.time);
    num("flip", in.flip);
    num("x", in.x);
    num("y", in.y);
    num("width", in.w);
    num("height", in.h);
    num("centerX", in.x + in.w / 2.0);
    num("caseHeight", in.case_h);
    num("floor", in.floor);
    num("columns", in.columns);
    num("screenWidth", kPanelW);
    num("screenHeight", kPanelH);
    JS_SetPropertyStr(ctx, arg, "loop", JS_NewBool(ctx, in.loop));
    if (in.slots) {
        JSValue list = JS_NewArray(ctx);
        for (std::size_t k = 0; k < in.slots->size(); ++k) {
            JS_SetPropertyUint32(ctx, list, static_cast<uint32_t>(k), JS_NewInt32(ctx, (*in.slots)[k]));
        }
        JS_SetPropertyStr(ctx, arg, "slots", list);
        num("selectedSlot", in.selected_slot);
        num("carrying", in.carrying);
        num("page", in.page);
        num("pageColumns", in.page_columns);
        num("pageRows", in.page_rows);
    }
    JS_SetPropertyStr(ctx, arg, "gpu", JS_NewBool(ctx, in.gpu));
    if (in.palette) {
        JSValue colors = JS_NewObject(ctx);
        for (const auto& [name, color] : *in.palette) {
            JS_SetPropertyStr(ctx, colors, name.c_str(), JS_NewString(ctx, Hex(color).c_str()));
        }
        JS_SetPropertyStr(ctx, arg, "colors", colors);
    }
    g_palette = in.palette;
    // (a frame's budget: a script that takes longer is stopped)
    impl->deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(40);
    JSValue result = JS_Call(ctx, impl->layout, JS_UNDEFINED, 1, &arg);
    JS_FreeValue(ctx, arg);
    if (JS_IsException(result)) {
        g_palette = nullptr;
        error = "layout(): " + ExceptionText(ctx);
        return false;
    }
    if (!JS_IsArray(result)) {
        g_palette = nullptr;
        JS_FreeValue(ctx, result);
        error = "layout() must return an array";
        return false;
    }
    int64_t n = 0;
    JS_GetLength(ctx, result, &n);
    n = std::min<int64_t>(n, 400);
    out.reserve(static_cast<std::size_t>(n));
    for (int64_t k = 0; k < n; ++k) {
        JSValue e = JS_GetPropertyUint32(ctx, result, static_cast<uint32_t>(k));
        if (JS_IsObject(e)) {
            const Reader r{ctx, e};
            LayoutItem item;
            item.place = static_cast<int>(std::lround(r.Num("place", 0)));
            item.x = static_cast<float>(r.Num("x", 0));
            item.y = static_cast<float>(r.Num("y", 0));
            item.h = static_cast<float>(r.Num("h", in.case_h));
            item.yaw = static_cast<float>(r.Num("yaw", 0));
            item.pitch = static_cast<float>(r.Num("pitch", 0));
            item.roll = static_cast<float>(r.Num("roll", 0));
            item.shade = static_cast<float>(r.Num("shade", 0));
            item.aspect = static_cast<float>(r.Num("aspect", 0.615));
            item.depth = static_cast<float>(r.Num("depth", 0.105));
            item.plain = r.Bool("plain", false);
            item.crop = r.Bool("crop", false);
            item.reflect = r.Bool("reflect", true);
            item.z = static_cast<float>(r.Num("z", static_cast<double>(k)));
            item.icon = r.Str("art") == "icon";
            item.gloss = static_cast<float>(r.Num("gloss", 0));
            item.outline = r.Bool("outline", false);
            item.radius = static_cast<float>(r.Num("radius", 0.024));
            item.empty = r.Bool("empty", false);
            item.slot = static_cast<int>(r.Num("slot", -1));
            item.model = r.Str("model");
            if (JSValue plate = r.Get("plate"); JS_IsObject(plate)) {
                const Reader pr{ctx, plate};
                item.plate_pad = static_cast<float>(pr.Num("padX", pr.Num("pad", 6)));
                item.plate_pad_y = static_cast<float>(pr.Num("padY", pr.Num("pad", 6)));
                item.plate_radius = static_cast<float>(pr.Num("radius", 0));
                item.plate_top = pr.Color("top", 0x60FFFFFFu);
                item.plate_bottom = pr.Color("bottom", item.plate_top);
                item.plate_glass = pr.Bool("glass", false);
                JS_FreeValue(ctx, plate);
            } else {
                JS_FreeValue(ctx, plate);
            }
            if (JSValue lab = r.Get("label"); JS_IsObject(lab)) {
                const Reader lr{ctx, lab};
                item.label = true;
                item.label_dx = static_cast<float>(lr.Num("dx", 0));
                item.label_dy = static_cast<float>(lr.Num("dy", 0));
                item.label_size = std::clamp(static_cast<int>(lr.Num("size", 18)), 8, 64);
                item.label_align = lr.Str("align", "center");
                item.label_sub = lr.Bool("sub", false);
                item.label_alpha = static_cast<float>(lr.Num("alpha", 1));
                item.label_accent = lr.Bool("accent", false);
                item.label_color = lr.Color("color", 0u);
                item.label_dim = lr.Color("dimColor", 0u);
                item.label_gap = static_cast<float>(lr.Num("gap", -1));
                item.label_title = lr.Bool("title", true);
                item.line_size = std::clamp(static_cast<int>(lr.Num("lineSize", 15)), 8, 48);
                item.label_width = static_cast<float>(lr.Num("width", 560));
                if (JSValue f = lr.Get("fields"); JS_IsArray(f)) {
                    int64_t n = 0;
                    JS_GetLength(ctx, f, &n);
                    for (int64_t k = 0; k < n && k < 12; ++k) {
                        JSValue e = JS_GetPropertyUint32(ctx, f, static_cast<uint32_t>(k));
                        if (const char* str = JS_IsString(e) ? JS_ToCString(ctx, e) : nullptr) {
                            item.fields.push_back(str);
                            JS_FreeCString(ctx, str);
                        }
                        JS_FreeValue(ctx, e);
                    }
                    JS_FreeValue(ctx, f);
                } else {
                    JS_FreeValue(ctx, f);
                }
                JS_FreeValue(ctx, lab);
            } else {
                JS_FreeValue(ctx, lab);
            }
            if (item.h > 0.0f && std::isfinite(item.x) && std::isfinite(item.y)) {
                out.push_back(item);
            }
        }
        JS_FreeValue(ctx, e);
    }
    JS_FreeValue(ctx, result);
    g_palette = nullptr;
    return true;
}

} // namespace Flow

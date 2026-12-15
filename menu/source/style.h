// SPDX-License-Identifier: GPL-2.0-or-later

// The menu's styles: how the library looks and moves. A style is a folder: style.json (its colours, background, text,
// buttons, cursor and rules) and layout.js (where each game stands, each frame: JavaScript, run by QuickJS-ng). The ones
// that come with the menu are built in (styles/ in the source, styles_builtin.h); a user's go in /nx2-flow/styles/<id>/.
// The wiki's Styles pages (docs/wiki/Styles.md) say everything a style can say.
#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "ui_views.h"

namespace Flow {

using SwitchFrontend::Ui::Canvas;
using SwitchFrontend::Ui::Image;
using SwitchFrontend::Ui::u32;
using SwitchFrontend::Ui::Model;
using SwitchFrontend::Ui::GlassLook;

/// What the user changed of a style's look (Settings > Look > Colours and fonts, or the companion), kept apart from the style
/// in /nx2-flow/style-looks.json by its id: a built-in style stays as it comes, and is updated with the menu.
struct StyleLook {
    // (background, background2, accent, text, textDim, panel, or any other name of the style's palette)
    std::map<std::string, u32> colors;
    std::string font;      // "": the style's; menu, bold, pixel
    float text_size{};     // 0: the style's; else a factor of its sizes (0.8..1.4)
    std::string shadow;    // "": automatic (when the text is hard to read on its background); on, off
    std::string glass;     // "": the style's; on, off
    float glass_blur{-1};  // (<0: the style's)
    u32 glass_tint{};      // (0: the style's)
    bool Empty() const {
        return colors.empty() && font.empty() && text_size == 0 && shadow.empty() && glass.empty() && glass_blur < 0 && glass_tint == 0;
    }
};

/// The names of the colours everyone can change (each style may name more in its "palette").
inline constexpr const char* kLookColors[] = {"background", "background2", "accent", "text", "textDim", "panel"};

/// One layer of a style's background, drawn back to front.
struct StyleLayer {
    std::string type;          // gradient, image, waves, bubbles, particles, glow, selected, shapes, checker, scanlines, grid, bar
    u32 color{0xFFFFFFFFu}, top{}, bottom{};
    float from{0.0f}, to{1.0f}; // (gradient: from where to where down the screen, 0..1; to_floor: down to the shelf's floor)
    bool from_floor{}, to_floor{};
    std::string file;          // (image: a PNG, JPEG or GIF in the style's folder)
    std::string fit{"cover"};  // cover, contain, stretch, tile
    float alpha{1.0f};
    float pulse_min{1.0f}, pulse_max{1.0f}, pulse_period{0.0f}; // (alpha going between the two, over the period in seconds)
    float scroll_x{}, scroll_y{}; // (pixels a second)
    float x{0.5f}, y{0.5f}, radius{300.0f};
    int count{3};
    float size_min{20.0f}, size_max{60.0f};
    float speed{1.0f}, amplitude{30.0f}, wavelength{400.0f}, thickness{80.0f};
    float line{1.0f};          // (grid, bar: a line's width in pixels)
    float flat{0.6f};          // (bar: the share of the screen's width, in its middle, where its edge is level)
    int seed{1};
    // (selected: where a game's own pictures are, and what to show without them)
    std::string images{"/nx2-flow/backgrounds"};
    std::string fallback{"cover"}; // cover, none
    std::string shown_for;  // (the game they were picked for)
    float shown_at{};
    // (the pictures, loaded when first drawn)
    bool loaded{};
    std::vector<Image> frames;
    std::vector<int> delays_ms;
    int total_ms{};
};

/// What a style shows once a game is chosen, before it starts (style.json's "launch"): a screen of the game's own (a "banner":
/// its picture, or its icon floating, its name, and Back, Start and Options), and an intro played as it starts.
struct StyleLaunch {
    // banner: the game's screen first, Start plays the intro; intro: the intro at once; zoom: its case brought forward, as
    // WiiFlow (Start plays the intro); none: started at once, no intro. Empty: zoom on a shelf that goes from side to side,
    // else the intro.
    std::string screen;
    std::string intro{"fade"}; // fade, zoom, waves, hero, insert, flash, none
    float seconds{1.2f};       // (the intro's length)
    std::string images{"/nx2-flow/backgrounds"}; // (where a game's own pictures are: <id or name>.jpg/.png/.gif, or a folder)
    std::string fallback{"icon"};  // (without one: icon, the game's icon floating; cover, its cover)
    u32 backdrop{0xFF000000u};     // (round the frame)
    u32 frame_top{0xFFF4F6F8u}, frame_bottom{0xFFC9D3DCu}; // (behind the icon, when there is no picture)
    u32 border{0xFFE6E6E6u};       // (the frame's edge)
    u32 bar{0xFFDCDDDFu};          // (the band the buttons are on)
    u32 button{0xFFFFFFFFu}, button_text{0xFF4A4A4Au}, ring{0xFF34BEEDu};
    u32 text{0xFF2E3238u}, text_dim{0xFF6A717Au}; // (the game's name and facts, without a picture)
    std::string start_label{"Start"}, back_label{"Back"};
    bool arrows{true};             // (the next and the previous game, at the sides: L and R)
    bool info{true};               // (the game's name and facts)
    bool gear{true};               // (a button for its options)
    std::string sound{"start"};    // (an effect played as the intro begins)
    // (a game's moving banner, a Wii disc's or a 3DS game's, on the zoom screen: "beside", over the facts beside its case, as
    // WiiFlow; "none". And its sound, there and on the banner screen)
    std::string banner{"beside"};
    bool banner_sound{true};
    // (the picture of the game shown, loaded when the game changes)
    std::string shown_for;
    std::vector<Image> frames;
    std::vector<int> delays_ms;
    int total_ms{};
};

/// A style's Media section (style.json's "media"): its movies in place of the games, shown as the games are, played by the
/// menu. Its buttons "games" and "media" switch between the two.
struct StyleMedia {
    bool enabled{};
    std::string folder{"/nx2-flow/movies"};          // (and its folders, one level down)
    std::vector<std::string> extensions{"mp4", "mkv"}; // (lower case, without the dot)
};

/// A button shown on the shelf: what it does stays the menu's (the button is fixed), the label is the style's.
struct StylePill {
    std::string action; // play, flip, options, start_settings, shelf, views
    std::string label;
};

struct Style {
    std::string id;             // the folder's name (a built-in's own)
    std::string name, author, description;
    bool builtin{};
    std::string folder;         // a user's: its folder on the card (as a path of the card); a built-in's: empty
    std::string origin;         // a user's: where it was found (its folder, or its .zip); a built-in's: empty
    std::string native;         // a built-in's: the menu's own drawing of it, used when the menu draws in software
    std::string layout_source;  // layout.js
    std::string layout_name;    // (where it came from, for messages)
    bool endless{true};
    bool folders{};
    std::string only; // (style.json's "only": the one source of views it is for, "homebrew"; empty: any view)
    std::string navigation{"line"}; // line (left and right), grid, vertical
    // (what A on a game does: "zoom", its case brought forward with a Start and an Options button, as WiiFlow; "start", started at
    // once. Empty: zoom in a line, start in a grid, a vertical list or an arranged style)
    std::string select;
    bool arrange{};              // the games in places of pages, moved by hand (A held), with empty places
    int arrange_columns{4}, arrange_rows{3};
    int columns{1};
    std::string theme{"user"};  // dark, light, or the user's setting
    std::map<std::string, u32> colors;
    std::vector<StyleLayer> background; // empty: the menu's own wall and floor
    bool reflection{true}, floating{true}, cases{true};
    bool show_header{true}, show_host{true}, show_counter{true};
    bool show_title{true}, show_subtitle{true};
    bool show_clock{};
    int clock_x{-1}, clock_y{40}, clock_size{20}; // (x -1: the middle)
    u32 clock_color{};        // (0: the text's)
    bool show_battery{};
    int battery_x{1180}, battery_y{40}, battery_size{18};
    // (an open folder's name, with an arrow back: where, how large, its colours; 0: the theme's)
    bool folder_title{true};
    int folder_x{32}, folder_y{30}, folder_size{24};
    u32 folder_color{}, folder_background{};
    int pixel_font{};        // (a pixel font: each of its pixels this many wide; 0 the menu's own font)
    bool text_bold{};        // (the user's: the shelf's text drawn heavier)
    float text_scale{1.0f};  // (the user's: the sizes of the text a layout.js writes beside its games, as the style's are)
    u32 text_shadow{};       // (a shadow under the shelf's text, of this colour; 0 none: the user's, or chosen to keep it legible)
    // (its colours by name, "$name" anywhere a colour is given: its own "palette", then the menu's names, then the user's)
    std::map<std::string, u32> palette;
    // (glass: how it looks, and what is glass without saying so: every plate behind a game, every box panel, every button)
    GlassLook glass;
    bool glass_plates{}, glass_panels{}, glass_buttons{};
    bool glass_off{};        // (the user turned it off: nothing is)
    // (the user's panel colour, for the plates a layout.js gives a colour of its own: 0 none)
    u32 plate_color{};
    std::string json;        // style.json as read (to read it again with the user's look)
    StyleLook look;          // (the user's, as applied)
    int pixelate{};          // (the games' pictures in squares of this many pixels)
    struct Text {
        std::string text;           // ({time}, {date}, {battery}, {title}, {publisher}, {index}, {count}, {style} are filled in)
        int x{-1}, y{40}, size{20}; // (x -1: the middle)
        u32 color{};                // (0: the text's colour)
        float blink{};              // (seconds a blink; 0 none)
        std::string align{"left"};  // (where x is: left, center, right; x -1 is always the middle)
    };
    /// A rounded box of its own (behind a clock, a title), or a picture of the style's folder (a logo), or the battery.
    struct Panel {
        std::string kind{"box"};    // box, image, battery
        float x{}, y{}, w{100}, h{40}, radius{12};
        u32 top{0xC0FFFFFFu}, bottom{0xC0FFFFFFu};
        std::string file;           // (image: in the style's folder)
        float alpha{1.0f};
        bool shadow{};
        bool glass{};               // (box: a pane of glass, its colours the tint)
        bool loaded{};
        Image img;
    };
    std::vector<Panel> panels;
    /// A button of its own, where the style puts it: what it does stays the menu's (the button's own), how it looks is the
    /// style's: its shape, its colours, a picture of the style's folder or one of the menu's icons.
    struct Button {
        std::string action;         // settings, transfer, style, options, start_settings, flip, exit, play
        float x{}, y{}, size{64};   // (its middle)
        float w{}, h{};             // (its own width and height; 0: size)
        std::string shape{"circle"}; // circle, rounded, square
        u32 background{0xFFFFFFFFu}, color{0xFF505050u};
        std::string icon;           // one of the menu's (gear, power, link, info, shelf, flip, check, search, refresh, back), or
        std::string file;           // a picture of the style's folder
        bool hint{true};            // the button's name on a small badge
        bool shadow{true};
        u32 ring{};                 // (a ring round it, of this colour; 0: none)
        float ring_width{3};
        std::string text;           // (words on it, under its icon or alone: placeholders as in texts)
        float text_size{16};
        // (a tab's button, "games" or "media": its colours while its section is the one shown; 0 the button's own)
        u32 active_background{}, active_color{};
        bool glass{};               // (its background a pane of glass, its colour the tint)
        bool loaded{};
        Image img;
    };
    std::vector<Button> buttons;
    std::vector<Text> texts;     // (its own words on the screen: a heading, a line of help)
    std::vector<std::string> button_row; // (round buttons in a row: settings, transfer, style, options, start_settings, flip, exit)
    int button_row_y{560}, button_row_gap{100};
    bool start_hint{};           // ("A Start" at the bottom right)
    u32 outline_color{};   // (0: the accent's)
    int title_y{-126}, title_size{28}, subtitle_y{-100}, subtitle_size{17}; // (from the bottom when negative)
    // (where across, and how: x -1 is the middle; align left, center, right; width wraps it, lines at most; 0 colours: the theme's)
    int title_x{-1}, title_width{0}, title_lines{1}, subtitle_x{-1};
    std::string title_align{"center"}, subtitle_align{"center"};
    u32 title_color{}, subtitle_color{};
    bool show_pills{true}, show_corners{true};
    bool focus_sides{};
    std::string key_x{"options"}, key_y{"flip"}; // (what X and Y do on the shelf: any button's action; X: the game's settings)
    bool labels{true};           // (the pad's button on each of the menu's buttons, where one does its work)          // (left and right past the games' ends reach buttons at the sides: only a style that has them there)
    std::vector<StylePill> pills; // empty: the menu's own
    // (its sounds: an effect's name to a WAV file of its folder, in place of the menu's own; its music, a WAV file of its folder)
    std::map<std::string, std::string> sounds;
    float sounds_volume{1.0f};
    std::string music;
    float music_volume{0.7f};
    std::string music_per_game;  // (a folder: <its title id>.wav or <its name>.wav there, the selected game's own music)
    bool music_loop{true};
    std::string cursor_file;
    std::string cursor_shape;    // (with no picture: hand, or the menu's arrow)
    int cursor_hot_x{}, cursor_hot_y{}, cursor_size{48};
    bool cursor_player{};
    std::string cursor_player_text{"P1"};
    u32 cursor_player_color{0xFFE0B000u};
    u32 cursor_color{}, cursor_outline{}; // (the drawn arrow's or hand's fill and edge; 0: its own white and dark)
    bool cursor_loaded{};
    std::map<std::string, Model> models; // (style.json's "models": made of boxes, or read from an OBJ file of its folder)
    StyleLaunch launch;
    StyleMedia media;
    Image cursor;
    std::string problem;        // what was wrong with it (it is listed, and not used)
};

/// Every style: the built-in ones first, then the card's (/nx2-flow/styles/*/style.json, or /nx2-flow/styles/*.zip, unpacked
/// once into /nx2-flow/cache/styles/), each by its folder's (or zip's) name; each with the user's look of it (LoadLooks).
std::vector<Style> LoadStyles();

/// The style a name stands for (a plugin's "layout", say): a built-in's id or name, a style's folder or zip name in
/// /nx2-flow/styles, or its full path. -1 when none is.
int FindStyle(const std::vector<Style>& styles, const std::string& wanted);

/// A style from anywhere on the card, by its full path: a folder with a style.json, or a style's .zip.
bool LoadStyleAt(const std::string& path, Style& style, std::string& why);

/// The user's looks of the styles (/nx2-flow/style-looks.json), by style id; and written back.
std::map<std::string, StyleLook> LoadLooks();
bool SaveLooks(const std::map<std::string, StyleLook>& looks);

/// The style read again from its style.json with this look of the user's (an empty one: as it comes).
void ApplyLook(Style& style, const StyleLook& look);

/// A style's colour as it stands for its look: the palette's (after the user's), else the menu's role's of that name.
u32 StyleColor(const Style& style, const std::string& name);

/// A built-in style written to /nx2-flow/styles/<id>-copy/ (or -copy2...), to start one's own from. `to`: the folder made.
bool CopyStyle(const Style& style, std::string& to, std::string& error);

/// The menu's colours as the style says (after the dark or light theme is applied).
void ApplyStyleColors(const Style& style);

/// The selected game, for a background layer of type "selected": its own pictures in a folder (by its title id or its name),
/// else its cover.
struct StyleSelected {
    const Image* cover{};
    std::string id;   // its title id (16 hex digits), or empty
    std::string name;
};

/// The style's background, its layers back to front. False when it has none (the menu draws its own).
bool DrawStyleBackground(Canvas& c, Style& style, float time, float floor, const StyleSelected& selected = {});

/// The launch screen's picture of the selected game (style.launch.images), loaded when the game is another; its frame at
/// `time` (a GIF moves), or null when the game has none.
const Image* LaunchPicture(Style& style, const StyleSelected& selected, float time);

/// A picture drawn into a rectangle, cut to fill it ("cover") or whole inside it ("contain"), as the backgrounds are drawn
/// (by the GPU when it draws the screen, under what is drawn on the canvas).
void DrawFitted(Canvas& c, const Image& img, float x0, float y0, float x1, float y1, float alpha, bool cover = true);

/// A soft disc (a shadow, a glow), as the backgrounds draw them.
void DrawSoftDisc(Canvas& c, float cx, float cy, float r, u32 inner, u32 outer);

/// A style's background layer drawn on its own (the launch intro's waves), with the menu's defaults for what it doesn't say.
void DrawLayerAlone(Canvas& c, StyleLayer& layer, float time);

/// A picture of the style's folder (a panel's, a button's), loaded the first time; null when it isn't there.
const Image* StylePicture(Style& style, const std::string& file, Image& img, bool& loaded);

/// The style's cursor (its picture loaded the first time); null when it has none.
const Image* StyleCursor(Style& style);

/// What layout.js is given each frame.
struct LayoutInput {
    int count{};
    float position{};      // the eased place of the selected game (on an endless shelf, past the games' own places)
    int selected{};        // the selected game's place
    float time{}, flip{};
    int x{}, y{}, w{}, h{}; // the shelf's area
    float case_h{}, floor{};
    bool loop{}, gpu{};
    int columns{1};
    // (an arranged style: each place's game or -1, the place selected, the page shown (eased), the game being moved)
    const std::vector<int>* slots{};
    int selected_slot{}, carrying{-1}, page_columns{4}, page_rows{3};
    float page{};
    const std::map<std::string, u32>* palette{}; // (the style's colours: ctx.colors, and "$name" in what it gives)
};

/// What layout.js says of one game: where it stands, how it is turned, what it is.
struct LayoutItem {
    int place{};           // its place (the game: the place's index, round the games on an endless shelf)
    float x{}, y{}, h{};   // its middle on screen, and its height
    float yaw{}, pitch{}, roll{};
    float shade{};
    float aspect{0.615f}, depth{0.105f};
    bool plain{};          // a plain card, no case's rim or hinge
    bool crop{};           // its picture keeps its shape: its middle fills the front, the rest is cut off
    bool reflect{true};
    float z{};             // drawn from the lowest to the highest
    bool icon{};           // its face is the game's icon, not its cover
    float gloss{};         // a glassy shine over its face, 0..1
    bool outline{};        // a ring round it (the selected one, say)
    float radius{0.024f};  // its corners' roundness, a share of its height
    float plate_pad{}, plate_pad_y{}, plate_radius{};  // a plate behind it, round its edges (glass, a frame): how far out, how round
    u32 plate_top{}, plate_bottom{};
    bool plate_glass{};    // its plate a pane of glass (plate.glass), its colours the tint
    bool empty{};          // an empty place of an arranged grid (only its plate is drawn)
    int slot{-1};          // its place in an arranged style (for the pointer)
    std::string model;     // a model of the style's, in place of a case
    // (its title written beside it: dx, dy from its middle; align left, center or right)
    bool label{};
    float label_dx{}, label_dy{};
    int label_size{18};
    std::string label_align{"center"};
    bool label_accent{};   // in the accent's colour
    bool label_title{true}; // the game's name first (false: only its facts)
    std::vector<std::string> fields; // facts under it, a line each: publisher, version, size, kind, id, slot, start, note, ...
    int line_size{15};
    float label_width{560}; // (longer lines are cut short)
    bool label_sub{};      // the publisher under the title
    float label_alpha{1.0f};
    u32 label_color{}, label_dim{}; // (the name's and the facts' colours; 0: the style's text and secondary text)
    float label_gap{-1.0f};         // (pixels between the name and the facts; below 0: a quarter of the name's size)
};

/// A style's layout.js, run each frame. One at a time: the style in use.
class StyleScript {
public:
    StyleScript();
    ~StyleScript();
    StyleScript(const StyleScript&) = delete;
    StyleScript& operator=(const StyleScript&) = delete;

    /// False, with `error`, when it doesn't load (a mistake in it, no function layout).
    bool Load(const Style& style, std::string& error);
    /// False, with `error`, when it fails or takes too long (a frame's budget).
    bool Layout(const LayoutInput& in, std::vector<LayoutItem>& out, std::string& error);
    void Unload();
    const std::string& Loaded() const { return loaded; }

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
    std::string loaded;
};

} // namespace Flow

// SPDX-License-Identifier: GPL-2.0-or-later

// The menu's GPU (gpu.h). The shaders draw exactly what ui_views.h's pixel loops draw: a cover as a quad whose left and right
// edges are vertical (BlitQuad: the picture across in x, down each column in y, a reflection under it), and a case's face in
// true perspective with its rounded corners, rim, hinge and seams (FillBoxTriangle, CaseDetail).

#include "gpu.h"

#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <switch.h>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <sys/stat.h>

#include <unordered_map>
#include <vector>

#include "ui_views.h"

using namespace SwitchFrontend::Ui;

namespace {

EGLDisplay g_display = EGL_NO_DISPLAY;
EGLSurface g_surface = EGL_NO_SURFACE;
EGLContext g_context = EGL_NO_CONTEXT;

constexpr float kW = static_cast<float>(kPanelW), kH = static_cast<float>(kPanelH);

const char* const kVertex = R"(
attribute vec2 a_pos;
attribute vec4 a_col;
attribute vec3 a_stw;
uniform vec2 u_screen;
varying vec4 v_col;
varying vec2 v_st;
void main() {
    vec2 ndc = vec2(a_pos.x / u_screen.x * 2.0 - 1.0, 1.0 - a_pos.y / u_screen.y * 2.0);
    // (a case's corner: w is how much perspective shrank it; given as the clip w's inverse, the face's s and t are then
    // interpolated in true perspective, as FillBoxTriangle does)
    float w = a_stw.z > 0.0 ? 1.0 / a_stw.z : 1.0;
    gl_Position = vec4(ndc * w, 0.0, w);
    v_col = a_col;
    v_st = a_stw.xy;
}
)";

const char* const kColor = R"(
precision mediump float;
varying vec4 v_col;
void main() { gl_FragColor = v_col; }
)";

// The canvas's layer: premultiplied.
const char* const kLayer = R"(
precision mediump float;
varying vec2 v_st;
uniform sampler2D u_tex;
void main() { gl_FragColor = texture2D(u_tex, v_st); }
)";

// A style's picture, its own see-through parts kept.
const char* const kPicture = R"(
precision mediump float;
varying vec2 v_st;
uniform sampler2D u_tex;
uniform float u_alpha;
void main() { vec4 c = texture2D(u_tex, v_st); gl_FragColor = vec4(c.rgb, c.a * u_alpha); }
)";

// A piece of a Wii layout: its material's colour from black to white by the texel, times its corner's colour.
const char* const kPiece = R"(
precision mediump float;
varying vec4 v_col;
varying vec2 v_st;
uniform sampler2D u_tex;
uniform float u_textured;
uniform vec4 u_black, u_white;
void main() {
    vec4 t = u_textured > 0.5 ? texture2D(u_tex, v_st) : vec4(1.0);
    gl_FragColor = clamp(u_black + (u_white - u_black) * t, 0.0, 1.0) * v_col;
}
)";

// BlitQuad.
const char* const kQuad = R"(
precision highp float;
uniform sampler2D u_tex;
uniform vec4 u_q0;       // x0, x1, top0, h0
uniform vec4 u_q1;       // top1, h1, u0, u1
uniform vec3 u_shade_to;
uniform float u_shade, u_mirror, u_gap, u_screen_h;
void main() {
    float px = gl_FragCoord.x, py = u_screen_h - gl_FragCoord.y;
    float t = clamp((px - u_q0.x) / (u_q0.y - u_q0.x), 0.0, 1.0);
    float top = u_q0.z + (u_q1.x - u_q0.z) * t;
    float h = u_q0.w + (u_q1.y - u_q0.w) * t;
    if (h < 1.0) discard;
    float u = u_q1.z + (u_q1.w - u_q1.z) * t;
    float v;
    float a = 1.0;
    if (u_mirror > 0.5) {
        float yb = top + h + 2.0 * u_gap;
        float ye = yb + h * 0.42;
        if (py < yb || py > ye) discard;
        v = 1.0 - (py - yb) / h;
        float f = 1.0 - (py - yb) / (ye - yb);
        a = 0.25 * f * f;
    } else {
        if (py < top || py > top + h) discard;
        v = (py - top) / h;
    }
    vec4 c = texture2D(u_tex, vec2(u, v));
    if (c.a < 0.125) discard;
    gl_FragColor = vec4(mix(c.rgb, u_shade_to, u_shade), a);
}
)";

// FillBoxTriangle with CaseDetail.
const char* const kBox = R"(
precision highp float;
varying vec2 v_st;
uniform sampler2D u_tex;
uniform float u_textured, u_kind, u_shade, u_mirror_floor, u_mirror_span, u_screen_h, u_radius, u_pixel, u_hinge;
uniform vec2 u_texsize;
uniform vec2 u_face;     // its size, in case heights
uniform vec2 u_urange;   // the part of the picture across it
uniform vec2 u_vrange;   // and down it
uniform vec3 u_plastic, u_solid, u_shade_to;
void main() {
    float s = v_st.x, t = v_st.y;
    float x = s * u_face.x, y = t * u_face.y;
    float r = min(u_radius, min(u_face.x, u_face.y) * (u_kind > 5.5 ? 0.5 : 0.30));
    float cx = x < r ? r - x : (x > u_face.x - r ? x - (u_face.x - r) : 0.0);
    float cy = y < r ? r - y : (y > u_face.y - r ? y - (u_face.y - r) : 0.0);
    if (cx > 0.0 && cy > 0.0 && cx * cx + cy * cy > r * r) discard;
    bool bare = false;
    float dark = 0.0;
    float rim = 0.014;
    if (u_kind > 5.5) {
        // a plain card: its corners only
    } else if (u_kind < 1.5) {
        float from_spine = u_kind < 0.5 ? x : u_face.x - x;
        float from_open = u_face.x - from_spine;
        if (y < rim || y > u_face.y - rim || from_open < rim) {
            bare = true;
            float e = y < rim ? rim - y : (y > u_face.y - rim ? y - (u_face.y - rim) : rim - from_open);
            dark = e < 0.004 ? 0.22 : 0.0;
        } else if (u_hinge > 0.5 && from_spine > 0.030 && from_spine < 0.036) {
            dark = 0.20;
        } else if (u_hinge > 0.5 && from_spine < 0.030) {
            dark = 0.06;
        }
    } else if (u_kind < 2.5) {
        if (y < rim || y > u_face.y - rim) bare = true;
    } else if (u_kind < 3.5) {
        bare = true;
        float across = abs(s - 0.5);
        bool notch = t > 0.44 && t < 0.56;
        if (across < (notch ? 0.20 : 0.06)) dark = notch ? 0.50 : 0.42;
        else if (across < (notch ? 0.26 : 0.10)) dark = 0.14;
    } else {
        bare = true;
        if (x > 0.045) {
            float across = abs(t - 0.5);
            if (across < 0.06) dark = 0.42;
            else if (across < 0.10) dark = 0.14;
        }
    }
    vec3 c = u_solid;
    if (bare) {
        c = u_plastic;
    } else if (u_textured > 0.5) {
        vec2 uv = vec2(u_urange.x + (u_urange.y - u_urange.x) * s, u_vrange.x + (u_vrange.y - u_vrange.x) * t);
        if (u_pixel > 1.0) uv = (floor(uv * u_texsize / u_pixel) + 0.5) * u_pixel / u_texsize;
        vec4 tx = texture2D(u_tex, uv);
        if (tx.a >= 0.125) c = tx.rgb;
    }
    c *= 1.0 - dark;
    c = mix(c, u_shade_to, u_shade);
    float a = 1.0;
    if (u_mirror_floor >= 0.0) {
        float py = u_screen_h - gl_FragCoord.y;
        float f = 1.0 - (py - u_mirror_floor) / max(u_mirror_span, 1.0);
        if (f <= 0.0 || py < u_mirror_floor) discard;
        a = 0.25 * f * f;
    }
    gl_FragColor = vec4(c, a);
}
)";

struct Program {
    GLuint id{};
    GLint screen{}, tex{};
    std::unordered_map<std::string, GLint> at;
    GLint U(const char* name) {
        auto it = at.find(name);
        if (it != at.end()) {
            return it->second;
        }
        const GLint loc = glGetUniformLocation(id, name);
        at.emplace(name, loc);
        return loc;
    }
};
Program g_color, g_layer, g_quad, g_box, g_picture, g_piece;
GLuint g_layer_tex;

struct Texture {
    GLuint id{};
    int used{}; // (the frame it was last drawn in: one not drawn for a while is let go)
};
std::unordered_map<u64, Texture> g_textures;
u64 g_next_id = 1;
int g_frame;

GLuint Compile(GLenum kind, const char* source, std::string& why) {
    const GLuint s = glCreateShader(kind);
    glShaderSource(s, 1, &source, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512] = {};
        glGetShaderInfoLog(s, sizeof log, nullptr, log);
        why = std::string{"shader compile failed: "} + log;
        glDeleteShader(s);
        return 0;
    }
    return s;
}

bool Link(Program& p, const char* fragment, std::string& why) {
    const GLuint vs = Compile(GL_VERTEX_SHADER, kVertex, why);
    const GLuint fs = vs ? Compile(GL_FRAGMENT_SHADER, fragment, why) : 0;
    if (!vs || !fs) {
        return false;
    }
    p.id = glCreateProgram();
    glAttachShader(p.id, vs);
    glAttachShader(p.id, fs);
    glBindAttribLocation(p.id, 0, "a_pos");
    glBindAttribLocation(p.id, 1, "a_col");
    glBindAttribLocation(p.id, 2, "a_stw");
    glLinkProgram(p.id);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(p.id, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[512] = {};
        glGetProgramInfoLog(p.id, sizeof log, nullptr, log);
        why = std::string{"shader link failed: "} + log;
        return false;
    }
    p.screen = glGetUniformLocation(p.id, "u_screen");
    p.tex = glGetUniformLocation(p.id, "u_tex");
    glUseProgram(p.id);
    glUniform2f(p.screen, kW, kH);
    if (p.tex >= 0) {
        glUniform1i(p.tex, 0);
    }
    return true;
}

struct Vertex {
    float x, y;
    float r, g, b, a;
    float s, t, w;
};

void Rgb(u32 c, float out[3]) {
    out[0] = (c & 0xFF) / 255.0f;
    out[1] = ((c >> 8) & 0xFF) / 255.0f;
    out[2] = ((c >> 16) & 0xFF) / 255.0f;
}

void Draw(Program& p, const Vertex* v, int n) {
    glUseProgram(p.id);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), &v[0].x);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), &v[0].r);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), &v[0].s);
    glDrawArrays(GL_TRIANGLES, 0, n);
}

/// A rectangle as two triangles, its colour top to bottom.
void Rect(Program& p, float x0, float y0, float x1, float y1, u32 top, u32 bottom, float s0 = 0, float t0 = 0, float s1 = 1,
          float t1 = 1) {
    float a[3], b[3];
    Rgb(top, a);
    Rgb(bottom, b);
    const float aa = ((top >> 24) & 0xFF) / 255.0f, ba = ((bottom >> 24) & 0xFF) / 255.0f;
    const Vertex v[6] = {
        {x0, y0, a[0], a[1], a[2], aa, s0, t0, 0}, {x1, y0, a[0], a[1], a[2], aa, s1, t0, 0}, {x1, y1, b[0], b[1], b[2], ba, s1, t1, 0},
        {x0, y0, a[0], a[1], a[2], aa, s0, t0, 0}, {x1, y1, b[0], b[1], b[2], ba, s1, t1, 0}, {x0, y1, b[0], b[1], b[2], ba, s0, t1, 0},
    };
    Draw(p, v, 6);
}

/// The GPU's copy of a picture: uploaded the first time it is drawn.
void Bind(const Image& img) {
    if (img.gpu_id != 0) {
        auto it = g_textures.find(img.gpu_id);
        if (it != g_textures.end()) {
            it->second.used = g_frame;
            glBindTexture(GL_TEXTURE_2D, it->second.id);
            if (img.gpu_stale) {
                glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, img.w, img.h, GL_RGBA, GL_UNSIGNED_BYTE, img.px.data());
                img.gpu_stale = false;
            }
            return;
        }
    }
    Texture t;
    glGenTextures(1, &t.id);
    glBindTexture(GL_TEXTURE_2D, t.id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, img.w, img.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, img.px.data());
    t.used = g_frame;
    img.gpu_id = g_next_id++;
    g_textures.emplace(img.gpu_id, t);
    img.gpu_stale = false;
}

class Sink final : public GpuSink {
public:
    void Gradient(int x, int y, int w, int h, u32 top, u32 bottom) override {
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        Rect(g_color, static_cast<float>(x), static_cast<float>(y), static_cast<float>(x + w), static_cast<float>(y + h), top, bottom);
    }

    void Quad(const Image& img, const struct Quad& q, float u0, float u1, float shade, u32 shade_to, bool mirror,
              float mirror_gap) override {
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        Bind(img);
        Program& p = g_quad;
        glUseProgram(p.id);
        glUniform4f(p.U("u_q0"), q.x0, q.x1, q.top0, q.h0);
        glUniform4f(p.U("u_q1"), q.top1, q.h1, u0, u1);
        float to[3];
        Rgb(shade_to, to);
        glUniform3f(p.U("u_shade_to"), to[0], to[1], to[2]);
        glUniform1f(p.U("u_shade"), std::clamp(shade, 0.0f, 1.0f));
        glUniform1f(p.U("u_mirror"), mirror ? 1.0f : 0.0f);
        glUniform1f(p.U("u_gap"), mirror_gap);
        glUniform1f(p.U("u_screen_h"), kH);
        const float top = std::min(q.top0, q.top1);
        const float hmax = std::max(q.h0, q.h1);
        const float bottom = std::max(q.top0 + q.h0, q.top1 + q.h1) + (mirror ? 2.0f * mirror_gap + hmax * 0.42f + 2.0f : 1.0f);
        Rect(p, std::floor(q.x0), mirror ? top : top - 1.0f, std::ceil(q.x1), bottom, 0xFFFFFFFFu, 0xFFFFFFFFu);
    }

    void Triangle(const Image* img, u32 solid, const BoxFace& face, const BoxVertex& a, const BoxVertex& b, const BoxVertex& d,
                  float shade, u32 shade_to, float mirror_floor, float mirror_span) override {
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        Program& p = g_box;
        glUseProgram(p.id);
        const bool textured = img != nullptr && !img->Empty();
        if (textured) {
            Bind(*img);
            glUniform2f(p.U("u_texsize"), static_cast<float>(img->w), static_cast<float>(img->h));
        }
        glUniform1f(p.U("u_pixel"), static_cast<float>(g_pixelate));
        glUniform1f(p.U("u_textured"), textured ? 1.0f : 0.0f);
        glUniform1f(p.U("u_kind"), static_cast<float>(face.kind));
        glUniform1f(p.U("u_radius"), face.radius);
        glUniform1f(p.U("u_hinge"), face.hinge ? 1.0f : 0.0f);
        glUniform2f(p.U("u_face"), face.w, face.h);
        glUniform2f(p.U("u_urange"), face.u0, face.u1);
        glUniform2f(p.U("u_vrange"), face.v0, face.v1);
        float c[3];
        Rgb(face.plastic, c);
        glUniform3f(p.U("u_plastic"), c[0], c[1], c[2]);
        Rgb(solid, c);
        glUniform3f(p.U("u_solid"), c[0], c[1], c[2]);
        Rgb(shade_to, c);
        glUniform3f(p.U("u_shade_to"), c[0], c[1], c[2]);
        glUniform1f(p.U("u_shade"), std::clamp(shade, 0.0f, 1.0f));
        glUniform1f(p.U("u_mirror_floor"), mirror_floor);
        glUniform1f(p.U("u_mirror_span"), mirror_span);
        glUniform1f(p.U("u_screen_h"), kH);
        const Vertex v[3] = {
            {a.x, a.y, 1, 1, 1, 1, a.u, a.v, a.w},
            {b.x, b.y, 1, 1, 1, 1, b.u, b.v, b.w},
            {d.x, d.y, 1, 1, 1, 1, d.u, d.v, d.w},
        };
        Draw(p, v, 3);
    }
    void Picture(const Image& img, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1,
                 float alpha) override {
        if (img.Empty()) {
            return;
        }
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        Bind(img);
        glUseProgram(g_picture.id);
        glUniform1f(g_picture.U("u_alpha"), std::clamp(alpha, 0.0f, 1.0f));
        Rect(g_picture, x0, y0, x1, y1, 0xFFFFFFFFu, 0xFFFFFFFFu, u0, v0, u1, v1);
    }

    void Triangles(const float* xy, const u32* colors, int count) override {
        if (count < 3) {
            return;
        }
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        std::vector<Vertex> v(static_cast<std::size_t>(count));
        for (int k = 0; k < count; ++k) {
            float c[3];
            Rgb(colors[k], c);
            v[k] = {xy[2 * k], xy[2 * k + 1], c[0], c[1], c[2], ((colors[k] >> 24) & 0xFF) / 255.0f, 0, 0, 0};
        }
        Draw(g_color, v.data(), count - count % 3);
    }

    void Piece(const Image* img, const float* xy, const float* st, const float* colors, const float* black, const float* white,
               int wrap_s, int wrap_t, const int* clip) override {
        if (clip[2] <= clip[0] || clip[3] <= clip[1]) {
            return;
        }
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        Program& p = g_piece;
        glUseProgram(p.id);
        const bool textured = img != nullptr && !img->Empty();
        if (textured) {
            Bind(*img);
            const auto mode = [](int wrap) { return wrap == 1 ? GL_REPEAT : wrap == 2 ? GL_MIRRORED_REPEAT : GL_CLAMP_TO_EDGE; };
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, mode(wrap_s));
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, mode(wrap_t));
        }
        glUniform1f(p.U("u_textured"), textured ? 1.0f : 0.0f);
        glUniform4f(p.U("u_black"), black[0], black[1], black[2], black[3]);
        glUniform4f(p.U("u_white"), white[0], white[1], white[2], white[3]);
        glEnable(GL_SCISSOR_TEST);
        // (the screen's y goes down, the GL's up)
        glScissor(clip[0], kPanelH - clip[3], clip[2] - clip[0], clip[3] - clip[1]);
        Vertex v[4];
        for (int k = 0; k < 4; ++k) {
            v[k] = {xy[2 * k], xy[2 * k + 1], colors[4 * k], colors[4 * k + 1], colors[4 * k + 2], colors[4 * k + 3], st[2 * k], st[2 * k + 1], 0};
        }
        const Vertex tri[6] = {v[0], v[1], v[3], v[0], v[3], v[2]};
        Draw(p, tri, 6);
        glDisable(GL_SCISSOR_TEST);
        if (textured) {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        }
    }
};
Sink g_sink;

} // namespace

namespace Gpu {

// (what the start did, and what Mesa and its Vulkan driver say of their troubles, which they say to the error stream: in
// sdmc:/nx2-flow/gpu-log.txt, for a report)
FILE* g_log;
void Log(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
void Log(const char* fmt, ...) {
    if (!g_log) {
        return;
    }
    va_list a;
    va_start(a, fmt);
    vfprintf(g_log, fmt, a);
    va_end(a);
    fflush(g_log);
}
bool Failed(std::string& why, const char* step) {
    char text[160];
    std::snprintf(text, sizeof text, "%s (EGL error %#x, GL error %#x)", step, eglGetError(), glGetError());
    why = text;
    Log("failed: %s\n", text);
    Stop();
    return false;
}

bool Start(std::string& why) {
    g_log = std::fopen("sdmc:/nx2-flow/gpu-log.txt", "w");
    if (g_log && freopen("sdmc:/nx2-flow/gpu-stderr.txt", "w", stderr)) {
        setvbuf(stderr, nullptr, _IONBF, 0);
    }
    setenv("MESA_DEBUG", "1", 1);
    setenv("MESA_LOG_LEVEL", "debug", 1);
    mkdir("sdmc:/nx2-flow/cache", 0777);
    mkdir("sdmc:/nx2-flow/cache/mesa", 0777);
    setenv("MESA_SHADER_CACHE_DIR", "sdmc:/nx2-flow/cache/mesa", 0);
    Log("nx2-flow GPU start\n");
    g_display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    Log("eglGetDisplay: %p (error %#x)\n", g_display, eglGetError());
    if (g_display == EGL_NO_DISPLAY) {
        return Failed(why, "EGL display unavailable");
    }
    EGLint major = 0, minor = 0;
    if (!eglInitialize(g_display, &major, &minor)) {
        return Failed(why, "EGL initialization failed");
    }
    Log("EGL %d.%d: %s, %s\nclient APIs: %s\nextensions: %s\n", major, minor, eglQueryString(g_display, EGL_VENDOR),
        eglQueryString(g_display, EGL_VERSION), eglQueryString(g_display, EGL_CLIENT_APIS), eglQueryString(g_display, EGL_EXTENSIONS));
    eglBindAPI(EGL_OPENGL_ES_API);
    const EGLint attributes[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RED_SIZE, 8,
                                 EGL_GREEN_SIZE,      8,                  EGL_BLUE_SIZE,    8,              EGL_ALPHA_SIZE, 8,
                                 EGL_NONE};
    EGLConfig config;
    EGLint n = 0;
    if (!eglChooseConfig(g_display, attributes, &config, 1, &n) || n < 1) {
        return Failed(why, "no compatible EGL config");
    }
    nwindowSetDimensions(nwindowGetDefault(), kPanelW, kPanelH);
    g_surface = eglCreateWindowSurface(g_display, config, reinterpret_cast<EGLNativeWindowType>(nwindowGetDefault()), nullptr);
    if (g_surface == EGL_NO_SURFACE) {
        return Failed(why, "EGL window surface creation failed");
    }
    const EGLint context[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    g_context = eglCreateContext(g_display, config, EGL_NO_CONTEXT, context);
    if (g_context == EGL_NO_CONTEXT || !eglMakeCurrent(g_display, g_surface, g_surface, g_context)) {
        return Failed(why, "OpenGL ES context creation failed");
    }
    Log("GL: %s, %s, %s\n", (const char*)glGetString(GL_VENDOR), (const char*)glGetString(GL_RENDERER), (const char*)glGetString(GL_VERSION));
    eglSwapInterval(g_display, 1);
    if (!Link(g_color, kColor, why) || !Link(g_layer, kLayer, why) || !Link(g_quad, kQuad, why) || !Link(g_box, kBox, why) ||
        !Link(g_picture, kPicture, why) || !Link(g_piece, kPiece, why)) {
        Log("failed: %s\n", why.c_str());
        Stop();
        return false;
    }
    glGenTextures(1, &g_layer_tex);
    glBindTexture(GL_TEXTURE_2D, g_layer_tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, kPanelW, kPanelH, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glViewport(0, 0, kPanelW, kPanelH);
    if (glGetError() != GL_NO_ERROR) {
        return Failed(why, "OpenGL ES setup error");
    }
    Log("started\n");
    g_gpu = &g_sink;
    return true;
}

void BeginFrame() {
    ++g_frame;
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
}

void EndFrame(Canvas& layer) {
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, g_layer_tex);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, layer.Width(), layer.Height(), GL_RGBA, GL_UNSIGNED_BYTE, layer.Data());
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    Rect(g_layer, 0, 0, kW, kH, 0xFFFFFFFFu, 0xFFFFFFFFu);
    eglSwapBuffers(g_display, g_surface);
    // (pictures not drawn for two seconds are let go: a cover off the shelf now, an icon drawn once)
    if (g_frame % 60 == 0) {
        for (auto it = g_textures.begin(); it != g_textures.end();) {
            if (g_frame - it->second.used > 120) {
                glDeleteTextures(1, &it->second.id);
                it = g_textures.erase(it);
            } else {
                ++it;
            }
        }
    }
}

void Stop() {
    g_gpu = nullptr;
    g_gpu_canvas = nullptr;
    if (g_display != EGL_NO_DISPLAY) {
        eglMakeCurrent(g_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (g_context != EGL_NO_CONTEXT) {
            eglDestroyContext(g_display, g_context);
        }
        if (g_surface != EGL_NO_SURFACE) {
            eglDestroySurface(g_display, g_surface);
        }
        eglTerminate(g_display);
    }
    g_display = EGL_NO_DISPLAY;
    g_surface = EGL_NO_SURFACE;
    g_context = EGL_NO_CONTEXT;
    g_textures.clear();
}

} // namespace Gpu

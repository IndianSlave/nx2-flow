#version 460
// nx2-flow's Switch 1 GPU (gpu_dk.cpp): compiled by uam when the menu is built, as gpu.cpp's GLES shader of the same name.

// (what gpu_dk.cpp's Uniforms gives each draw, in its order)
layout(std140, binding = 0) uniform U {
    vec4 q0;       // quad: x0, x1, top0, h0
    vec4 q1;       // quad: top1, h1, u0, u1
    vec4 shade;    // shade_to's rgb, and the shade in w
    vec4 p0;       // quad: mirror, gap. box: textured, kind, mirror floor, mirror span
    vec4 p1;       // box: radius, pixel, hinge
    vec4 face;     // box: the face's size (xy), the texture's (zw)
    vec4 range;    // box: the picture across (xy) and down (zw)
    vec4 plastic;  // box
    vec4 solid;    // box
    vec4 black;    // piece
    vec4 white;    // piece
    vec4 misc;     // picture: its alpha (x). piece: textured (x)
};
layout(location = 0) in vec4 v_col;
layout(location = 1) in vec2 v_st;
layout(location = 2) noperspective in vec2 v_px;
layout(location = 0) out vec4 out_color;
layout(binding = 0) uniform sampler2D u_tex;
void main() {
    float u_textured = p0.x, u_kind = p0.y, u_mirror_floor = p0.z, u_mirror_span = p0.w;
    float u_radius = p1.x, u_pixel = p1.y, u_hinge = p1.z;
    vec2 u_face = face.xy, u_texsize = face.zw;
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
    vec3 c = solid.rgb;
    if (bare) {
        c = plastic.rgb;
    } else if (u_textured > 0.5) {
        vec2 uv = vec2(range.x + (range.y - range.x) * s, range.z + (range.w - range.z) * t);
        if (u_pixel > 1.0) uv = (floor(uv * u_texsize / u_pixel) + 0.5) * u_pixel / u_texsize;
        vec4 tx = texture(u_tex, uv);
        if (tx.a >= 0.125) c = tx.rgb;
    }
    c *= 1.0 - dark;
    c = mix(c, shade.rgb, shade.w);
    float a = 1.0;
    if (u_mirror_floor >= 0.0) {
        float py = v_px.y;
        float f = 1.0 - (py - u_mirror_floor) / max(u_mirror_span, 1.0);
        if (f <= 0.0 || py < u_mirror_floor) discard;
        a = 0.25 * f * f;
    }
    out_color = vec4(c, a);
}

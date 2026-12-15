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
    vec4 t = misc.x > 0.5 ? texture(u_tex, v_st) : vec4(1.0);
    out_color = clamp(black + (white - black) * t, 0.0, 1.0) * v_col;
}

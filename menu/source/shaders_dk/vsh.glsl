#version 460
// nx2-flow's Switch 1 GPU (gpu_dk.cpp): compiled by uam when the menu is built, as gpu.cpp's GLES shader of the same name.

layout(location = 0) in vec2 a_pos;
layout(location = 1) in vec4 a_col;
layout(location = 2) in vec3 a_stw;
layout(location = 0) out vec4 v_col;
layout(location = 1) out vec2 v_st;
// (the screen's pixel, y down, as gpu.cpp's shaders take it from gl_FragCoord: here not interpolated in perspective)
layout(location = 2) noperspective out vec2 v_px;
void main() {
    vec2 ndc = vec2(a_pos.x / 1280.0 * 2.0 - 1.0, 1.0 - a_pos.y / 720.0 * 2.0);
    float w = a_stw.z > 0.0 ? 1.0 / a_stw.z : 1.0;
    gl_Position = vec4(ndc * w, 0.0, w);
    v_col = a_col;
    v_st = a_stw.xy;
    v_px = a_pos;
}

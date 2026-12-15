#version 460
// nx2-flow's Switch 1 GPU (gpu_dk.cpp): compiled by uam when the menu is built, as gpu.cpp's GLES shader of the same name.
layout(location = 0) in vec4 v_col;
layout(location = 1) in vec2 v_st;
layout(location = 2) noperspective in vec2 v_px;
layout(location = 0) out vec4 out_color;
layout(binding = 0) uniform sampler2D u_tex;
void main() { out_color = texture(u_tex, v_st); }

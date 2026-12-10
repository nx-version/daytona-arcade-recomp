#version 460
// src/app/gpu/m2.hlsl vs_poly for deko3d (uam): the same code in GLSL. Keep the two in step.
layout(std140, binding = 0) uniform ScreenUBO { vec2 size; vec2 pad; } screen;

layout(location = 0) in vec2 i_pos;
layout(location = 1) in float i_depth;
layout(location = 2) in vec3 i_oz;
layout(location = 3) in vec4 i_color;
layout(location = 4) in uvec4 i_info;
layout(location = 5) in uvec2 i_more;

layout(location = 0) noperspective out vec3 v_oz;
layout(location = 1) flat out vec4 v_color;
layout(location = 2) flat out uvec4 v_info;
layout(location = 3) flat out uvec2 v_more;

void main() {
    gl_Position = vec4(i_pos.x / screen.size.x * 2.0 - 1.0, 1.0 - i_pos.y / screen.size.y * 2.0, i_depth, 1.0);
    v_oz = i_oz;
    v_color = i_color;
    v_info = i_info;
    v_more = i_more;
}

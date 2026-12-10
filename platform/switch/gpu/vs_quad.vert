#version 460
// src/app/gpu/m2.hlsl vs_quad for deko3d (uam): the same code in GLSL. Keep the two in step.
layout(std140, binding = 0) uniform ScreenUBO { vec2 size; vec2 pad; } screen;

layout(location = 0) in vec2 i_pos;
layout(location = 1) in vec2 i_uv;

layout(location = 0) out vec2 v_uv;

void main() {
    gl_Position = vec4(i_pos.x / screen.size.x * 2.0 - 1.0, 1.0 - i_pos.y / screen.size.y * 2.0, 0.0, 1.0);
    v_uv = i_uv;
}

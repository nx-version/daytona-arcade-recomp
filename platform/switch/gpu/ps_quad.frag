#version 460
// src/app/gpu/m2.hlsl ps_quad for deko3d (uam): the same code in GLSL. Keep the two in step.
layout(location = 0) in vec2 v_uv;
layout(binding = 0) uniform sampler2D layer_tex;
layout(location = 0) out vec4 o_color;

void main() {
    const vec4 c = texture(layer_tex, v_uv);
    if (all(equal(c, vec4(0.0)))) discard;
    o_color = vec4(c.rgb, 1.0);
}

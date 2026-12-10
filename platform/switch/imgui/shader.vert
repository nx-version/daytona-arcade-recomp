#version 460
// Dear ImGui's SDL_GPU vertex shader (extern/imgui/backends/sdlgpu3/shader.vert) for deko3d:
// the same code, with deko3d's per-stage binding (uniform buffer 0 = binding 0).
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUV;
layout(location = 2) in vec4 aColor;

layout(std140, binding = 0) uniform UBO
{
    vec2 uScale;
    vec2 uTranslate;
} ubo;

layout(location = 0) out vec4 vColor;
layout(location = 1) out vec2 vUV;

void main()
{
    vColor = aColor;
    vUV = aUV;
    gl_Position = vec4(aPos * ubo.uScale + ubo.uTranslate, 0, 1);
    gl_Position.y *= -1.0f; // SDL_GPU's clip space is +Y up on every driver, deko3d's too
}

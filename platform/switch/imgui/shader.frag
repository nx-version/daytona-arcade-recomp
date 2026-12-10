#version 460
// Dear ImGui's SDL_GPU fragment shader (extern/imgui/backends/sdlgpu3/shader.frag) for deko3d:
// the same code, with deko3d's per-stage binding (texture 0 = binding 0).
layout(location = 0) in vec4 vColor;
layout(location = 1) in vec2 vUV;

layout(binding = 0) uniform sampler2D sTexture;

layout(location = 0) out vec4 fColor;

void main()
{
    fColor = vColor * texture(sTexture, vUV);
}

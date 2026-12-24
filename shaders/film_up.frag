#version 440
// The easter egg's film part (Film.cpp): glow, a step up.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
layout(binding = 1) uniform sampler2D t;
layout(std140, binding = 0) uniform U { vec4 a; } u; // half a pixel of the source (xy), gain
void main() { vec2 px = u.a.xy; vec3 s = vec3(0); s += texture(t, uv + px * vec2(-2, 0)).rgb + texture(t, uv + px * vec2(2, 0)).rgb + texture(t, uv + px * vec2(0, 2)).rgb + texture(t, uv + px * vec2(0, -2)).rgb;
    s += 2. * (texture(t, uv + px).rgb + texture(t, uv - px).rgb + texture(t, uv + px * vec2(1, -1)).rgb + texture(t, uv + px * vec2(-1, 1)).rgb); o = vec4(s / 12. * u.a.z, 1); }

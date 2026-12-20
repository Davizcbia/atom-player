#version 440
// All steps of the glow in one small picture, so that the large one has to look only once.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
layout(binding = 1) uniform sampler2D b1;
layout(binding = 2) uniform sampler2D b2;
layout(binding = 3) uniform sampler2D b3;
layout(binding = 4) uniform sampler2D b4;
layout(binding = 5) uniform sampler2D b5;

// Smoothly larger (a cubic in four looks): drawn straight from point to point, the coarse steps show as squares round a bright light.
vec3 smoothly(sampler2D t, vec2 at)
{
    vec2 size = vec2(textureSize(t, 0)), p = at * size - 0.5, f = fract(p);
    p -= f;
    vec2 f2 = f * f, f3 = f2 * f;
    vec2 w0 = (1.0 - f) * (1.0 - f) * (1.0 - f) / 6.0, w1 = (4.0 - 6.0 * f2 + 3.0 * f3) / 6.0, w3 = f3 / 6.0, w2 = 1.0 - w0 - w1 - w3;
    vec2 g0 = w0 + w1, g1 = w2 + w3;
    vec2 a = (p - 0.5 + w1 / g0) / size, b = (p + 1.5 + w3 / g1) / size;
    return g0.y * (g0.x * texture(t, a).rgb + g1.x * texture(t, vec2(b.x, a.y)).rgb) + g1.y * (g0.x * texture(t, vec2(a.x, b.y)).rgb + g1.x * texture(t, b).rgb);
}

void main()
{
    o = vec4(texture(b1, uv).rgb * 0.5 + texture(b2, uv).rgb * 0.7 + smoothly(b3, uv) * 0.9
           + smoothly(b4, uv) * 1.0 + smoothly(b5, uv) * 1.2, 1.0);
}

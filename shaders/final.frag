#version 440
// The picture as shown: light plus its glow, a flash on the drop, darker corners, film-like roll-off.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
layout(binding = 1) uniform sampler2D scene;
layout(binding = 2) uniform sampler2D soft; // all of the glow, see glow.frag
layout(binding = 3) uniform sampler2D solid; // screens and rocks, if they are there
layout(std140, binding = 0) uniform U {
    vec4 a;     // glow, flash, vignette, grain
    vec4 b;     // time, colour split, width, height
    vec4 flash; // colour; w: the whole picture turned down (0: not at all)
    vec4 also;  // are there solid things
    vec4 out_;  // light itself instead of numbers for an ordinary screen?, the number for white, how much brighter than white a small light may be, a large one
    vec4 far;   // how far strong colours go towards P3
} u;

// Numbers of P3, told in sRGB's: what is outside of it is below 0.
const mat3 P3 = mat3(1.2249, -0.0420, -0.0197, -0.2247, 1.0419, -0.0786, 0.0, 0.0, 1.0979);
vec3 film(vec3 x) { return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }

void main()
{
    vec2 d = uv - 0.5;
    vec2 split = d * u.b.y;
    bool apart = abs(u.b.y) * max(u.b.z, u.b.w) > 0.2; // the colours are less than a point of the screen apart: one look is enough
    vec3 c = texture(scene, uv).rgb;
    if (apart) { c.r = texture(scene, uv + split).r; c.b = texture(scene, uv - split).b; }
    if (u.also.x > 0.5) c += vec3(texture(solid, uv + split).r, texture(solid, uv).g, texture(solid, uv - split).b);
    vec3 glow = texture(soft, uv).rgb;
    c += glow * (u.a.x / 4.3);
    c += u.flash.rgb * u.a.y * (1.2 * dot(glow, vec3(0.33)) + 0.05 * exp(-dot(d, d) * 14.0));
    c *= 1.0 - u.a.z * dot(d, d) * 1.6;
    vec3 lit = film(c);
    if (u.out_.z > 1.001) { // HDR: the same picture up to white, and then on instead of stopping. Large bright areas stay calmer than sparks
        float most = mix(u.out_.z, u.out_.w, smoothstep(0.15, 1.2, dot(glow, vec3(0.2126, 0.7152, 0.0722)) / 4.3)) - 1.0;
        vec3 t = max(c - 0.45, 0.0), s = t * t / (t + 0.6);
        lit += most * s / (s + most * 1.2 + 0.001);
    }
    c = lit * (1.0 - u.flash.w); // after the roll-off: the lines are far brighter than white, less light alone would not show
    float top = max(c.r, max(c.g, c.b)), v = pow(top, 1.0 / 2.2);
    float grain = v > 0.012 ? (fract(52.9829189 * fract(dot(gl_FragCoord.xy + floor(u.b.x * 60.0) * 5.588, vec2(0.06711056, 0.00583715)))) - 0.5) * u.a.w : 0.0; // against bands; black stays black (and costs nothing)
    if (u.out_.x > 0.5) {
        if (u.far.x > 0.0) c = mix(c, P3 * c, u.far.x * smoothstep(0.12, 0.55, (top - min(c.r, min(c.g, c.b))) / max(top, 1e-4))); // pale ones (skin) stay
        c = min(c, vec3(u.out_.z)) + grain * 2.2 * pow(v, 1.2);
        o = vec4(c * u.out_.y, 1.0);
        return;
    }
    o = vec4(pow(c, vec3(1.0 / 2.2)) + grain, 1.0);
}

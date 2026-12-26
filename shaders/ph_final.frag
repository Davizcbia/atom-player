#version 440
// The second easter egg: glow, then as the show's recording looks. In HDR the brightest light may go above white.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
layout(binding = 1) uniform sampler2D t;
layout(binding = 2) uniform sampler2D b;
layout(std140, binding = 0) uniform U { vec4 a; vec4 c; vec4 d; } u; // glow, gate, -, - | time, alpha, linear?, white | how far above white small and large lights may go, how much of P3 the screen shows, its finest step
const mat3 P3 = mat3(1.2249, -.0420, -.0196, -.2249, 1.0420, -.0786, 0., 0., 1.0983);
float h31(vec3 p) { p = fract(p * .1031); p += dot(p, p.zyx + 31.32); return fract((p.x + p.y) * p.z); }
void main()
{
    vec3 glow = texture(b, uv).rgb, c = max((texture(t, uv).rgb + glow * u.a.x) * u.a.y, 0.);
    bool light = u.c.z > .5; float x = max(c.r, max(c.g, c.b)), large = dot(glow, vec3(.25, .6, .15)) * .30;
    // Up to .6 nothing changes; above it the light is pressed together, on an ordinary screen below white, on an HDR one as far as it goes (large lights less far).
    float P = light ? max(1., mix(u.d.x, u.d.y, smoothstep(.3, 1.2, large))) : 1., y = x < .6 ? x : .6 + (P - .6) * (1. - exp(-(x - .6) / (P - .6 + .25)));
    c *= y / max(x, 1e-5); c = mix(c, vec3(y), .60 * smoothstep(1., 6., x) * smoothstep(.08, .40, c.r / max(y, 1e-4)));
    float T = u.c.x, n = (h31(vec3(gl_FragCoord.xy, mod(T * 60., 997.))) + h31(vec3(gl_FragCoord.yx + 71., mod(T * 60., 991.))) - 1.) * .6 * u.d.w; // against bands: as fine as the screen's own steps
    if (light) {
        // The show's blue and its fire lie outside sRGB: on a screen that has them they are shown as deep as they are.
        float least = min(c.r, min(c.g, c.b)), full = smoothstep(.35, .90, (y - least) / max(y, 1e-4)), blue = smoothstep(.05, .45, (c.b - c.r) / max(y, 1e-4)), fire = smoothstep(.25, .70, (c.r - c.b) / max(y, 1e-4));
        c = mix(c, max(P3 * c, -.2), u.d.z * full * max(blue, .75 * fire));
        o = vec4((c + n * (2.2 * pow(max(c, 0.) + 1e-5, vec3(.5455)) + .03)) * u.c.w, u.c.y); return;
    }
    vec3 v = mix(12.92 * c, 1.055 * pow(c, vec3(1. / 2.4)) - .055, step(.0031308, c)); o = vec4(v + n, u.c.y);
}

#version 440
// The four places after the Sphere shows: glow, then as the screen there looks: a strong red stays red however bright it is, only orange goes to yellow and white to white.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
layout(binding = 1) uniform sampler2D t;
layout(binding = 2) uniform sampler2D b;
layout(std140, binding = 0) uniform U { vec4 a; vec4 c; vec4 d; } u; // glow, gate, how far the place has opened (1: all of it), what is round it meanwhile: 0 black, 1 the scene before | time, alpha, linear?, white | how far above white small and large lights may go, how much of P3 the screen shows, its finest step
const mat3 P3 = mat3(1.2249, -.0420, -.0196, -.2249, 1.0420, -.0786, 0., 0., 1.0983);
float h31(vec3 p) { p = fract(p * .1031); p += dot(p, p.zyx + 31.32); return fract((p.x + p.y) * p.z); }
void main()
{
    vec3 glow = texture(b, uv).rgb, c = max((texture(t, uv).rgb + glow * u.a.x) * u.a.y, 0.);
    bool light = u.c.z > .5; float large = dot(glow, vec3(.3, .5, .2)) * .30, P = light ? max(1., mix(u.d.x, u.d.y, smoothstep(.3, 1.2, large))) : 1.;
    c = mix(c, .62 + (P - .62) * (1. - exp(-(c - .62) / (P - .62 + .12))), step(.62, c));
    float seen = 1.; if (u.a.z < 1.) { vec2 d = uv - vec2(.5, .62), size = vec2(textureSize(t, 0)); float R = u.a.z * 1.95; seen = 1. - smoothstep(R - .6, R, length(d * vec2(size.x / size.y, 1.))); if (u.a.w < .5) { c *= seen; seen = 1.; } } // it opens out of the middle instead of being there at once
    float T = u.c.x, n = (h31(vec3(gl_FragCoord.xy, mod(T * 60., 997.))) + h31(vec3(gl_FragCoord.yx + 71., mod(T * 60., 991.))) - 1.) * .6 * u.d.w;
    if (light) { float y = max(c.r, max(c.g, c.b)), least = min(c.r, min(c.g, c.b)), full = smoothstep(.35, .90, (y - least) / max(y, 1e-4)); c = mix(c, max(P3 * c, -.2), u.d.z * full); o = vec4((c + n * (2.2 * pow(max(c, 0.) + 1e-5, vec3(.5455)) + .03)) * u.c.w, u.c.y * seen); return; }
    vec3 v = mix(12.92 * c, 1.055 * pow(c, vec3(1. / 2.4)) - .055, step(.0031308, c)); o = vec4(v + n, u.c.y * seen);
}

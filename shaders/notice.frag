#version 440
// What is said before anything moves (the warning about flashing light), and the hint to a new person where the side bar is. In the side bar's own manner: beams of light from the left
// edge, made of fine grains. In the warning nothing moves at all.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
layout(binding = 1) uniform sampler2D words; // colours times their own alpha
layout(std140, binding = 0) uniform U {
    vec4 screen; // width, height in pixels; light itself instead of numbers?; the number for white
    vec4 how;    // 1 the warning, 2 the hint; how far it is over (0 .. 1); pixels in a point; how much of the hint is there
    vec4 beams;  // the heights of two beams, how thick, which one was chosen (-1: none yet)
    vec4 reach;  // how long each, how bright each
    vec4 colour;
    vec4 box;    // where the words stand, in pixels
} u;
float h21(vec2 p) { vec3 q = fract(vec3(p.xyx) * .1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
float beam(vec2 p, float y, float thick, float len) // soft along its edges, paler and looser towards its end
{
    float a = abs(p.y - y) / thick, x = p.x / max(len, 1.), body = exp(-a * a * 2.2) * (1. - smoothstep(.45, 1., x)) * (1. - .55 * x), px = max(1., u.how.z);
    vec2 cell = floor(p / (1.25 * px)); float g = h21(cell), loose = exp(-a * a * .9) * (1. - smoothstep(.75, 1.25, x)) * smoothstep(.0, .5, x);
    return body * (.50 + .75 * g * g) + step(.965, g) * loose * .8;
}
void main()
{
    vec2 p = gl_FragCoord.xy; if (u.screen.w < 0.) p.y = u.screen.y - p.y; float over = u.how.y, dark = u.how.x < 1.5 ? 1. - smoothstep(.15, 1., over) : 0.; vec3 c = vec3(0.);
    for (int k = 0; k < 2; k++) {
        if (u.reach[k] <= 0.) continue; bool mine = u.beams.w == float(k); float go = mine ? over * over : 0.;
        float b = beam(p, u.beams[k], u.beams.z * (1. + go * 26.), u.reach[k] * (1. + go * 3.)) * u.reach[2 + k] * (mine ? 1. - over : u.beams.w < 0. ? 1. : max(0., 1. - 3. * over));
        c += mix(u.colour.rgb, vec3(1.), .25) * b;
    }
    vec2 q = (p - u.box.xy) / u.box.zw; vec4 w = all(greaterThanEqual(q, vec2(0.))) && all(lessThan(q, vec2(1.))) ? textureLod(words, q, 0.) * (u.how.x < 1.5 ? max(0., 1. - 3.5 * over) : u.how.w) : vec4(0.);
    c = c * (1. - w.a) + w.rgb; float a = max(dark, w.a); float lit = max(c.r, max(c.g, c.b)); a = max(a, min(1., lit * .6));
    if (u.screen.z > .5) { c = pow(c, vec3(2.2)) * abs(u.screen.w); a = 1. - pow(1. - a, 2.2); }
    o = vec4(c, a);
}

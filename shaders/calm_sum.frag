#version 440
// "Fewer flashes": how bright each of six by four parts of the picture may be now. It may go dark at once, but it comes back slowly, whatever the scene does: light that is chopped
// several times a second is so turned down to a small quiver.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
layout(std140, binding = 0) uniform U { vec4 a; } u; // seconds since the last picture; light itself instead of numbers?; the number for white; nothing is known from before
layout(binding = 1) uniform sampler2D now;
layout(binding = 2) uniform sampler2D was;
void main()
{
    float s = 0.;
    for (int y = 0; y < 20; y++) for (int x = 0; x < 20; x++) { vec3 c = max(textureLod(now, (floor(gl_FragCoord.xy) + (vec2(x, y) + .5) / vec2(20., 20.)) / vec2(6., 4.), 0.).rgb, 0.); c = u.a.y > .5 ? c / u.a.z : pow(c, vec3(2.2)); s += min(1.5, dot(c, vec3(.2126, .7152, .0722)) * .6 + max(c.r, max(c.g, c.b)) * .4); }
    s /= 400.; float before = texelFetch(was, ivec2(gl_FragCoord.xy), 0).r, may = u.a.w > .5 ? s : min(s, before + u.a.x * (.07 + .38 * before));
    o = vec4(may, s > 1e-5 ? clamp(may / s, 0., 1.) : 1., 0., 1.);
}

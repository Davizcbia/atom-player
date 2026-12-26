#version 440
// A picture in a dark, half clear disc with a soft rim, dim and coloured as in the show: red on the left, lilac on the right, later orange and rose.
layout(location = 0) in vec2 q;
layout(location = 0) out vec4 o;
layout(std140, binding = 0) uniform U { vec4 a, b, c, d; } u; // as ph_disc.vert
layout(binding = 1) uniform sampler2D A;
layout(binding = 2) uniform sampler2D B;
void main()
{
    float r = length(q); if (r >= 1.) discard;
    float rim = 1. - smoothstep(.80, 1., r);
    vec2 uv = vec2(q.x, -q.y) * .5 + .5;
    vec3 t = pow(mix(texture(A, uv).rgb, texture(B, uv).rgb, u.c.w), vec3(2.2));
    float l = dot(t, vec3(.27, .62, .11)), base = .92;
    vec3 c, dark; int look = int(u.b.z + .5);
    // What the show's own have, linear: dark parts and the brightest.
    if (look == 1)      { c = l * vec3(.95, .072, .038) + t * .09; dark = vec3(.030, .005, .030); }
    else if (look == 2) { c = mix(t, vec3(l), .35) * vec3(.46, .33, .52); dark = vec3(.050, .017, .070); base = .84; }
    else if (look == 3) { c = l * vec3(.86, .165, .035) + t * .12; dark = vec3(.050, .008, .012); }
    else if (look == 4) { c = l * vec3(.62, .105, .15) + t * .16; dark = vec3(.060, .016, .042); base = .88; }
    else                { c = t * vec3(.66, .54, .50); dark = vec3(.022, .014, .040); base = .72; }
    if (u.d.x > .5) { c = mix(c, t * .86, look > 4 ? .80 : .66); dark *= .55; } // real covers keep most of their own colours, so that one knows them
    c *= 1. - .35 * r * r * r;
    c *= min(1., (u.d.x > .5 ? .70 : .62) / max(max(c.r, max(c.g, c.b)), 1e-4)); // never near white
    float a = rim * (base + (1. - base) * smoothstep(.0, .30, l)) * u.a.w;
    o = vec4((dark + c) * a, a);
}

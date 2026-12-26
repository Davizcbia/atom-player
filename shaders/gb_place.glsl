// Where a place of the cloth is: r how far from the hole it is now, a which way it lay from the middle when the cloth was flat; row 0 now, 1 when the shutter opened.
layout(binding = 1) uniform sampler2D table; // over sqrt(r / 1.5): how far turned, height, how much of the waves is left, slope
layout(binding = 2) uniform sampler2D waves;
vec4 look(float r, int row) { float x = sqrt(clamp(r / 1.5, 0., 1.)) * 511.; int i = min(int(x), 510); return mix(texelFetch(table, ivec2(i, row), 0), texelFetch(table, ivec2(i + 1, row), 0), x - float(i)); }
// One long fold winds into the hole while it opens: the side towards us lies higher, and falls off steeply behind.
float fold(float r, float way) { if (u.calm.w <= 0.) return 0.; float x = fract((way + 2. * log(r + .08) - u.lid.w) / 6.2831853 + .90), s = x < .87 ? .5 - smoothstep(0., .87, x) : smoothstep(.87, 1., x) - .5; return u.calm.w * s * exp(-r * r / .95) * smoothstep(.12, .52, r); }
vec3 place(float r, vec2 a, int row, out vec2 m)
{
    vec4 p = look(r, row); float q = row == 0 ? u.pull.x : u.pull.y; m = a * sqrt(max(r * r + q, 0.));
    float w = p.x + (row == 0 ? u.turn.x : u.turn.y), c = cos(w), s = sin(w); vec2 d = vec2(a.x * c - a.y * s, a.x * s + a.y * c);
    float h = look(r * (1. - u.skew.z * dot(vec2(d.y, d.x), u.skew.xy) * smoothstep(0., .25, r)), row).y;
    return vec3(d.y * r, h + fold(r, atan(d.y, d.x)) + p.z * textureLod(waves, m / 3. + .5, 0.).r, d.x * r); // turning takes the near side to the right
}

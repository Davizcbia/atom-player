// The third easter egg (GoBack.cpp): what all its shaders know. The slab's top is the square -1 .. 1, y is up, we stand at +z; seconds are those of the official recording.
layout(std140, binding = 0) uniform U {
    mat4 vp, vp0;   // now, and when the shutter opened
    vec4 eye;       // xyz: where we stand; w: how much of the picture's width one unit takes, one unit away
    vec4 X, Y, Z;   // our right, up, ahead; X.w Y.w: where straight ahead lies in the picture; Z.w: how high the fire lies
    vec4 pic;       // the picture's size, the grains' picture's size
    vec4 clock;     // second, how long the shutter is open, the waves' own clock, how many grains
    vec4 turn;      // how far the slab has turned now and when the shutter opened, squares a side, how much of its sides is there
    vec4 pull;      // how much of the cloth is down the hole (as an area), now and before; how high the waves, how high the wrinkles
    vec4 hole;      // the hole's mouth: height, radius; how the column of grains widens: at its foot, with height
    vec4 sink;      // how much of the sky is drawn in (an area), now and before; how far down one has fallen that was in the column from the start, how they turn
    vec4 burst;     // how far they have flown out again, now and before; how bright all of them; how strong the haze between them
    vec4 fire;      // how bright the ball, its radius, how bright the column, how high it stands
    vec4 lamp;      // light on the cloth: from the back left, all round, from the sky behind, from the fire
    vec4 glow;      // the glow round the fire, how bright the grains in the column, sink.z when the shutter opened, how bright what is not drawn in yet
    vec4 skew;      // the whirl is wider to one side: that way (x, z), by how much; how far the grains melt into one light
    vec4 more;      // the slab rising (second), how many of the grains in the column are left, how hot the grains, how much of the cloth's underside glows
    vec4 last;      // the grains let go and fall: for how long, now and before; how empty it is where the slab stands; how far from the middle the waves have come
    vec4 beat;      // the song's drums before the slab: seconds since the last two beats, how strong they are
    vec4 calm;      // the sky drawn together (1: not), now and before; how far it has drifted; the fold's height in the cloth
    vec4 lid;       // the white-hot surface in the hole: how high, how bright, out to which ring there can be any; which way the fold lies
    vec4 fog;       // the mist round the falling grains: how thick, up to what height, how warm; the clouds of the burst
    vec4 blast;     // the burst now in the sky: whether there was one yet, its own chance
    vec4 hue;       // which side of it is red (x, y), how much of it, how deep its colours are
} u;
vec4 rnd(uint i, uint s) // four numbers of their own for every grain
{
    uvec4 v = uvec4(i, s, i ^ 0x9E3779B9u, s * 0x85EBCA6Bu + 1u); v = v * 1664525u + 1013904223u; v.x += v.y * v.w; v.y += v.z * v.x; v.z += v.x * v.y; v.w += v.y * v.z; v ^= v >> 16u; v.x += v.y * v.w; v.y += v.z * v.x; v.z += v.x * v.y; v.w += v.y * v.z; return vec4(v) / 4294967296.;
}
float h21(vec2 p) { vec3 q = fract(vec3(p.xyx) * .1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }

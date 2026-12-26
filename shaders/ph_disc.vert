#version 440
// The second easter egg: one of the round pictures that float past (Discs.h).
layout(location = 0) out vec2 q;
layout(std140, binding = 0) uniform U { vec4 a, b, c, d; } u; // width, height, k, fade | its middle from the middle of what is seen (y up), look, time | how a circle is stretched (xx, xy, yy), from the first picture to the second
void main()
{
    q = vec2((gl_VertexIndex & 1) != 0 ? 1. : -1., (gl_VertexIndex & 2) != 0 ? 1. : -1.);
    vec2 p = u.b.xy + vec2(u.c.x * q.x + u.c.y * q.y, u.c.y * q.x + u.c.z * q.y);
    gl_Position = vec4(2. * p.x * u.a.z / u.a.x, 2. * p.y * u.a.z / u.a.y, .5, 1.);
}

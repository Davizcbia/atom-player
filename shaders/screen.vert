#version 440
// A screen: a piece of a cylinder around the viewer, upright, a little tilted.
layout(location = 0) in vec4 a; // angle, y, half its width, half its height
layout(location = 1) in vec4 b; // radius, roll, level, what it shows
layout(location = 2) in vec4 c; // which part of the cover: middle, half size
layout(location = 3) in vec4 d; // white, which colours, seed, how far a line has run
layout(location = 4) in vec4 e; // a sign: where it ends on the sheet
layout(location = 0) out vec2 uv;
layout(location = 1) out vec2 on;
layout(location = 2) flat out vec4 how;
layout(location = 3) flat out vec4 more;
layout(location = 4) flat out vec4 part;
layout(location = 5) flat out vec4 ends;
layout(std140, binding = 0) uniform U {
    mat4 camera;
    vec4 eye;  // w: time
    vec4 pal0; // w: how much of all this is there
    vec4 pal1; // w: exposure of the cover
    vec4 pal2; // w: how tall the mark is against its width, 0: none
    vec4 room; // light from below, a shaft in the middle, a flash, width / height
} u;
void main()
{
    vec2 q = vec2(float(gl_VertexIndex >> 1) / 8.0, float(gl_VertexIndex & 1)) * 2.0 - 1.0;
    vec2 p = q * a.zw;
    p = vec2(p.x * cos(b.y) - p.y * sin(b.y), p.x * sin(b.y) + p.y * cos(b.y));
    float angle = a.x + p.x / b.x;
    gl_Position = u.camera * vec4(b.x * sin(angle), a.y + p.y, 2.0 - b.x * cos(angle), 1.0);
    uv = c.xy + vec2(q.x, -q.y) * c.zw;
    on = q;
    how = b;
    more = d;
    part = vec4(c.zw, a.zw);
    ends = e;
}

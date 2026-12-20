#version 440
// One triangle over the whole target, as far away as can be: what is already drawn nearer (the subject) stands before it.
layout(location = 0) out vec2 uv;
void main()
{
    vec2 p = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));
    uv = vec2(p.x, 1.0 - p.y);
    gl_Position = vec4(p * 2.0 - 1.0, 0.99999, 1.0);
}

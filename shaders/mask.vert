#version 440
// The subject as something solid: writes only how far away it is, so that what is behind it is not seen (see paint.comp).
layout(location = 0) in vec4 at; // place on the screen, half its size in pixels
layout(location = 0) out vec2 uv;
layout(std140, binding = 0) uniform U { vec4 screen; } u;
void main()
{
    vec2 c = vec2(float(gl_VertexIndex & 1), float(gl_VertexIndex >> 1)) * 2.0 - 1.0;
    gl_Position = vec4(at.xy + c * at.w * 2.0 / u.screen.xy, at.z, 1.0);
    uv = c;
}

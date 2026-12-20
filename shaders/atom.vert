#version 440
// A particle as a small soft dot facing the camera, drawn long when it moves fast. Everything about it was worked
// out by paint.comp; everything adds up as light.
layout(location = 0) in vec4 at;    // place on the screen, half its length in pixels
layout(location = 1) in vec2 wide;  // half its width; is it an even disc
layout(location = 2) in vec2 axis;
layout(location = 3) in vec4 light;
layout(location = 0) out vec2 uv;
layout(location = 1) out vec3 color;
layout(location = 2) flat out vec2 size; // in pixels; 0: a soft dot
layout(std140, binding = 0) uniform U { vec4 screen; } u;
void main()
{
    vec2 c = vec2(float(gl_VertexIndex & 1), float(gl_VertexIndex >> 1)) * 2.0 - 1.0;
    vec2 off = axis * c.x * at.w + vec2(-axis.y, axis.x) * c.y * wide.x;
    gl_Position = vec4(at.xy + off * 2.0 / u.screen.xy, at.z, 1.0);
    size = wide.y > 0.5 ? vec2(at.w, wide.x) : vec2(0.0);
    uv = c;
    color = light.rgb;
}

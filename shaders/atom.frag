#version 440
layout(location = 0) in vec2 uv;
layout(location = 1) in vec3 color;
layout(location = 2) flat in vec2 size;
layout(location = 0) out vec4 o;
void main()
{
    if (size.x > 0.0) { // an even disc with a soft edge
        float off = (1.0 - length(uv)) * min(size.x, size.y);
        o = vec4(color * clamp(off / max(0.35 * size.y, 1.0) , 0.0, 1.0), 1.0);
        return;
    }
    float g = max(exp(-dot(uv, uv) * 4.0) - 0.0183, 0.0);
    o = vec4(color * g, 1.0);
}

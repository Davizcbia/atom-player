#version 440
// The dark room behind the screens: light that comes up from below, a shaft of it in the middle.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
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
    vec2 p = vec2((uv.x - 0.5) * u.room.w, 1.0 - uv.y); // y: 0 at the bottom
    float low = exp(-2.2 * length(vec2(p.x * 0.75, p.y + 0.15)));
    vec3 c = mix(u.pal0.rgb, vec3(0.75), 0.25) * u.room.x * (0.11 * low + 0.003);
    float wide = 0.10 + 0.22 * (1.0 - p.y);
    c += mix(u.pal0.rgb, vec3(0.9), 0.35) * u.room.y * 0.34 * exp(-p.x * p.x / (wide * wide)) * (0.35 + 0.65 * (1.0 - p.y));
    c += mix(u.pal0.rgb, vec3(0.9), 0.6) * u.room.z * 0.30 * (0.35 + 0.65 * exp(-1.2 * p.y));
    o = vec4(c * u.pal0.w, 1.0);
}

#version 440
// Broken stone: lit from behind and above, so that most of it stays dark and one edge shines.
layout(location = 0) in vec3 world;
layout(location = 1) in vec3 facing;
layout(location = 2) in vec3 own;
layout(location = 3) flat in float seed;
layout(location = 0) out vec4 o;
layout(std140, binding = 0) uniform U {
    mat4 camera;
    vec4 eye;  // w: time
    vec4 pal0; // w: how much of all this is there
    vec4 pal1; // w: exposure of the cover
    vec4 pal2; // w: how tall the mark is against its width, 0: none
    vec4 room; // light from below, a shaft in the middle, a flash, width / height
} u;
float hash(vec3 p) { return fract(sin(dot(p, vec3(127.1, 311.7, 74.7))) * 43758.5453); }
float noise(vec3 p)
{
    vec3 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(mix(hash(i), hash(i + vec3(1, 0, 0)), f.x), mix(hash(i + vec3(0, 1, 0)), hash(i + vec3(1, 1, 0)), f.x), f.y),
               mix(mix(hash(i + vec3(0, 0, 1)), hash(i + vec3(1, 0, 1)), f.x), mix(hash(i + vec3(0, 1, 1)), hash(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}
void main()
{
    vec3 see = normalize(u.eye.xyz - world);
    // Cracks and grain at four sizes, as height: what slopes away from the light is dark.
    vec3 q = own * 3.1 + seed * 40.0;
    float e = 0.02, h = 0.0;
    vec3 slope = vec3(0.0);
    for (int k = 0; k < 4; ++k) {
        float f = pow(2.3, float(k)), w = pow(0.55, float(k)), at = 1.0 - abs(2.0 * noise(q * f) - 1.0);
        h += w * at;
        slope += w * (vec3(1.0 - abs(2.0 * noise(q * f + vec3(e * f, 0, 0)) - 1.0), 1.0 - abs(2.0 * noise(q * f + vec3(0, e * f, 0)) - 1.0), 1.0 - abs(2.0 * noise(q * f + vec3(0, 0, e * f)) - 1.0)) - at) / e;
    }
    vec3 n = normalize(normalize(facing) - slope * 0.045);
    vec3 stone = (seed > 0.6 ? vec3(0.40, 0.32, 0.20) : vec3(0.25, 0.27, 0.31)) * (0.35 + 0.5 * h);
    vec3 above = normalize(vec3(0.45, 0.65, -0.62)), side = normalize(vec3(-0.85, 0.1, -0.25));
    vec3 c = stone * (max(dot(n, above), 0.0) * vec3(1.25, 1.17, 1.0) + max(dot(n, side), 0.0) * mix(u.pal0.rgb, vec3(0.8), 0.3) * 0.9);
    c += pow(max(dot(n, normalize(above + see)), 0.0), 18.0) * vec3(0.16);
    c += stone * (u.pal0.rgb * 0.10 * u.room.x * max(-n.y, 0.0) + vec3(0.35) * u.room.z);
    c += u.pal0.rgb * 0.01 * u.room.x + vec3(0.06) * u.room.z;
    o = vec4(c * u.pal0.w, 1.0);
}

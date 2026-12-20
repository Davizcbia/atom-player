#version 440
layout(location = 0) in vec3 place;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec4 at;    // w: size
layout(location = 3) in vec4 turn;
layout(location = 4) in vec4 shape; // w: seed
layout(location = 0) out vec3 world;
layout(location = 1) out vec3 facing;
layout(location = 2) out vec3 own;
layout(location = 3) flat out float seed;
layout(std140, binding = 0) uniform U {
    mat4 camera;
    vec4 eye;  // w: time
    vec4 pal0; // w: how much of all this is there
    vec4 pal1; // w: exposure of the cover
    vec4 pal2; // w: how tall the mark is against its width, 0: none
    vec4 room; // light from below, a shaft in the middle, a flash, width / height
} u;
vec3 turned(vec3 v) { return v + 2.0 * cross(turn.xyz, cross(turn.xyz, v) + turn.w * v); }
void main()
{
    world = at.xyz + turned(place * shape.xyz) * at.w;
    facing = turned(normal / shape.xyz);
    own = place;
    seed = shape.w;
    gl_Position = u.camera * vec4(world, 1.0);
}

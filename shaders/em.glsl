// The phoenix's embers (Embers.cpp): the finest grains of fire, shed by its feathers and left to the air. No grain is remembered from one picture to the next:
// where it is follows from when and where a feather let go of it, so any second can be drawn on its own. Needs ph_pose.glsl.
layout(std140, binding = 2) uniform E {
    vec4 pic;  // width and height of the picture they are added up in, how many grains there are, how much light one stands for
    vec4 when; // the newest sample's time, how much light in all, the slope the smallest grains are drawn at, how many of the pixels of the whole picture one of these is
    vec4 much; // of the feathers' faces, their tips, the tail, loose ones
    vec4 air;  // how fast the broad eddies turn, the fine ones, how large they are, how soon the air stops what is thrown
    vec4 go;   // how much of the wing's own way they take along, how far they are thrown, how they rise, how much they run together
    vec4 life; // the shortest, the longest, how large a grain is, how uneven they are
    vec4 look; // how hot, how much of the sky they hide, how far in on the feather they begin, how much they flicker
    vec4 more; // how far the loose ones are thrown, how far out of focus what is near is, how fast the air goes round the bird, the haze between the grains
} e;
const int TM = 420, TS = 25, TV = 4; // of the way the feathers went: moments (sixtieths of a second), places along the wing, places along a feather; twice for the wings, once for the tail
int cell(int j, int side, int s, int v) { return ((j * 3 + side) * TS + s) * TV + v; }
const float kV[4] = float[4](.30, .58, .84, 1.00);
uvec4 pcg(uvec4 v)
{
    v = v * 1664525u + 1013904223u; v.x += v.y * v.w; v.y += v.z * v.x; v.z += v.x * v.y; v.w += v.y * v.z; v ^= v >> 16u;
    v.x += v.y * v.w; v.y += v.z * v.x; v.z += v.x * v.y; v.w += v.y * v.z; return v;
}
vec4 rnd(uint a, uint b) { return vec4(pcg(uvec4(a, b, a ^ 0x9E3779B9u, b + 77u)) >> 8u) / 16777216.; }
vec3 bell(vec4 r) { float a = sqrt(-2. * log(max(r.x, 1e-6))), b = sqrt(-2. * log(max(r.z, 1e-6))); return vec3(a * cos(6.2832 * r.y), a * sin(6.2832 * r.y), b * cos(6.2832 * r.w)); }

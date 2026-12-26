// The beginning (Dawn.cpp): where the two and the one of light are. All lengths are shares of the show's picture; a figure's own measure is its height.
layout(std140, binding = 2) uniform Dw {
    vec4 couple; // x, y (down), height, how much of it is there
    vec4 light;  // the same
    vec4 ring;   // its middle, from corner to corner
    vec4 more;   // how far the wings of light are open, how much they still curl, which figure is drawn, how far it is turned
} w;
#include "dw_flood.glsl"
vec4 seen(vec2 s, float z) { return vec4(2. * (s - u.eye.xy) * vec2(1., -1.) * u.a.z / u.a.xy, z, 1.); } // from the show's picture (y down) to the screen

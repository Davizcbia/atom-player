#version 440
#extension GL_GOOGLE_include_directive : require
// The second easter egg: the bird's solid parts (Bird.h): beak, eyes, hide, legs, claws.
layout(location = 0) in vec3 iP;
layout(location = 1) in vec3 iN;
layout(location = 2) in vec2 iUv;
layout(location = 3) in vec2 iK; // what, which bone
layout(location = 0) out vec3 pos;
layout(location = 1) out vec3 nor;
layout(location = 2) out vec2 vu;
layout(location = 3) out vec3 own;   // where on the bird, before it moves
layout(location = 4) flat out float kind;
#include "ph_pose.glsl"
void main()
{
    Pose P = poseAt(u.a.w); vec3 p = iP, n = iN, m = iN; own = iP;
    if (iK.x < .5) { const vec3 root1 = vec3(0., .0385, .1215); p = root1 + (p - root1) * P.h.w; } // the beak from its root
    if (iK.y > 1.5) legPose(P, iK.y > 2.5 ? 1. : -1., p, n, m); else { if (iK.x > 2.5 && iK.x < 3.5 && iK.y < .5) { p = breast(P, p); p.xy *= 1. - hangs(P) * (.34 * smoothstep(-.02, .04, p.z) + .42 * smoothstep(.015, .045, p.z)); /* well under the feathers that hang from its bent neck */ } tailPose(P, p, n, m); neckPose(P, p, n, m); }
    p = slight(p, u.a.w, iK.y > 1.5); pos = turn(P.q, p) + P.p; nor = turn(P.q, n); vu = iUv; kind = iK.x;
    gl_Position = pos.z < u.near.x || (iK.y > 1.5 && P.g.z > .97) ? /* in flight its legs are not seen */ vec4(0, 0, -1, 1) : onto(pos);
}

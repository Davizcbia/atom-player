#version 440
#extension GL_GOOGLE_include_directive : require
layout(location = 0) in vec3 at;
layout(location = 1) in vec4 own;   // what it is, which one, -, -
layout(location = 2) in vec2 place; // on it, 0 .. 1
layout(location = 0) out vec4 v_own;
layout(location = 1) out vec2 v_uv;
layout(location = 2) out float v_z;
layout(location = 3) out vec3 v_at;
#include "dm.glsl"
void main() { vec3 p = at; if ((own.x > 29.5 && own.x < 39.) || (own.x > 47.5 && own.x < 55.5)) p.z += u.fx[6].x; if (u.tone[0].w > 9.5 && u.tone[0].w < 10.5 && own.x > 37.5 && own.x < 41.5) { // the hall of lamps: each hangs from its place and swings
        float an = u.fx[5].y * sin(u.fx[5].z + own.y * .95 + own.z * .6) * own.z + u.fx[5].w * own.z; if (own.x < 38.5) p.x += tan(an) * 10.5; else { vec2 at0 = vec2(own.z * 5., 6.2), d = p.xy - at0; p.xy = at0 + mat2(cos(an), sin(an), -sin(an), cos(an)) * d; } }
    if (own.x < .5 && own.y > .5) { float S = u.tone[2].w * own.z; p.xy = vec2((place.x - .5) * S, own.w + (u.tone[3].w + 3.42) * own.z + (1. - place.y) * S); } if (u.tone[0].w > 10.5 && u.tone[0].w < 11.5) p = u.fx[7].xyz + at * u.fx[7].w; gl_Position = u.vp[0] * vec4(p, 1.); v_own = own; v_uv = place; v_z = gl_Position.w; v_at = p; }

#version 440
#extension GL_GOOGLE_include_directive : require
// The phoenix's sky: the clouds stand still and come from a picture made once (ph_heaven.frag), the stars before them fly towards us (em_star.comp).
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
layout(binding = 2) uniform sampler2D heaven;
layout(binding = 3) uniform sampler2D stars;
#include "ph_pose.glsl"
void main()
{
    vec4 c = texelFetch(heaven, ivec2(gl_FragCoord.xy), 0);
    // The blue of the fixed cameras, the same all through (47 73 182 in the middle).
    c.rgb *= vec3(.90, 1.13, 1.16);
    o = vec4(c.rgb + textureLod(stars, uv, 0.).rgb * c.a, 1);
}

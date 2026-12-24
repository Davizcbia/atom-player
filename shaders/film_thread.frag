#version 440
#extension GL_GOOGLE_include_directive : require
#include "film_hoop.glsl"
layout(location = 0) in vec2 across;
layout(location = 1) in vec4 light;
layout(location = 2) in vec2 spot;
layout(location = 3) in float front;
layout(location = 0) out vec4 o;
void main()
{
    vec3 r = normalize(vec3(spot, u.ball.w)), c = u.ball.xyz; float b = dot(r, c), hid = smoothstep(1.012, .994, dot(c, c) - b * b) * step(0., b);
    float x = across.x, a = light.w > .5 ? exp(-x * x * 8.) * .9 + .16 * exp(-x * x * 2.2) : exp(-x * x * 3.2); a *= smoothstep(1., .8, abs(x));
    float along = sin(across.y * 3.14159265); float f = across.y; a *= light.w > .5 ? mix(pow(along, .75), pow(1. - f, 1.3) * smoothstep(0., .22, f) * 1.6, .75) : along * along; // it runs on: bright at its head, fading behind
    float see = mix(1., mix(front * .05, smoothstep(.0, .40, front), light.z), hid); // the planet hides what is behind it
    see *= mix(1., 1. - mix(mix(.96, .996, smoothstep(51.5, 52.8, u.view.w)), 1., smoothstep(55., 59., u.view.w)) * front, u.beat.w); // from inside only the far wall is seen
    o = vec4(vec3(.80, .92, .85) * light.y * a * a * see, light.x * a * see);
}

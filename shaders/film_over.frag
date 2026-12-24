#version 440
// The easter egg's film part (Film.cpp): the second drop's curtains, drawn at half the size, laid over the picture.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
layout(binding = 1) uniform sampler2D t;
void main() // a small tent, so that no single pixel of the half size shows
{
    vec2 px = .5 / vec2(textureSize(t, 0));
    o = vec4(.25 * (texture(t, uv + px * vec2(.7, .3)).rgb + texture(t, uv + px * vec2(-.7, -.3)).rgb + texture(t, uv + px * vec2(-.3, .7)).rgb + texture(t, uv + px * vec2(.3, -.7)).rgb), 0.);
}

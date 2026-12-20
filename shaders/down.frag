#version 440
// Half the size, softly: one step of the glow.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
layout(binding = 1) uniform sampler2D src;
void main()
{
    vec2 t = 1.0 / vec2(textureSize(src, 0));
    vec3 c = texture(src, uv + t * vec2(-1.0, -1.0)).rgb + texture(src, uv + t * vec2(1.0, -1.0)).rgb
           + texture(src, uv + t * vec2(-1.0, 1.0)).rgb + texture(src, uv + t * vec2(1.0, 1.0)).rgb;
    o = vec4(c * 0.25, 1.0);
}

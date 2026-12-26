#version 440
// The side bar: dark frosted glass over the finished picture, what is written on it, and the small round button that opens it.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
layout(binding = 1) uniform sampler2D soft;  // the picture, already blurred for its glow (a sixteenth)
layout(binding = 2) uniform sampler2D words; // what the panel says, colours times their own alpha
layout(std140, binding = 0) uniform U {
    vec4 box;    // of the panel, in points of the screen: left, top, width, height
    vec4 how;    // corner, how much of it is there, how much of the button, how large a point of the window is
    vec4 screen; // width, height; light itself instead of numbers for an ordinary screen?, the number for white
    vec4 button; // middle, radius, is the mouse on it (1), is there a new version (2)
} u;

float rounded(vec2 p, vec2 half_, float r) { vec2 q = abs(p) - half_ + r; return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r; }
vec3 film(vec3 x) { return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }
vec3 glass(vec2 at)
{
    vec2 t = 1.2 / vec2(textureSize(soft, 0));
    vec3 c = vec3(0.0);
    for (int k = 0; k < 8; ++k) { float a = float(k) * 0.7854; c += texture(soft, at + t * vec2(cos(a), sin(a)) * (k % 2 == 0 ? 1.0 : 2.0)).rgb; }
    c = pow(film(c / 8.0), vec3(1.0 / 2.2));
    return mix(c * 0.55, vec3(0.055, 0.060, 0.072), 0.62); // dark enough for white letters, whatever flashes behind
}
vec3 shown(vec3 c) { return u.screen.z > 0.5 ? pow(max(c, 0.0), vec3(2.2)) * u.screen.w : c; }
void main()
{
    vec2 px = gl_FragCoord.xy;
    float one = u.how.w;
    vec4 sum = vec4(0.0);
    if (u.how.y > 0.0) {
        vec2 half_ = u.box.zw * 0.5, p = px - u.box.xy - half_;
        float d = rounded(p, half_, u.how.x), in_ = clamp(0.5 - d, 0.0, 1.0);
        float shade = 0.30 * exp(-max(d, 0.0) / (10.0 * one));
        if (u.screen.z > 0.5) shade = 1.0 - pow(1.0 - shade, 2.2);
        sum = vec4(0.0, 0.0, 0.0, shade * (1.0 - in_));
        if (in_ > 0.0) {
            vec3 c = glass(px / u.screen.xy);
            c += 0.16 * smoothstep(-1.6 * one, -0.4 * one, d) * (0.55 + 0.45 * smoothstep(half_.y, -half_.y, p.y)); // a thin line of light along the edge
            vec4 w = texture(words, (px - u.box.xy) / u.box.zw);
            c = c * (1.0 - w.a) + w.rgb;
            sum = vec4(shown(c) * in_, in_ + sum.a);
        }
        sum *= u.how.y;
    }
    if (u.how.z > 0.0) {
        vec2 p = px - u.button.xy;
        float d = length(p) - u.button.z, in_ = clamp(0.5 - d, 0.0, 1.0);
        if (in_ > 0.0) {
            vec3 c = glass(px / u.screen.xy) + 0.10 * mod(u.button.w, 2.0) + 0.16 * smoothstep(-1.6 * one, -0.4 * one, d);
            vec2 q = p / one;
            float sign_ = abs(rounded(q, vec2(9.0, 7.0), 2.6)) - 0.75; // a window with a side bar
            sign_ = min(sign_, max(abs(q.x + 3.2) - 0.75, abs(q.y) - 7.0));
            c = mix(c, vec3(0.90), clamp(0.5 - sign_ * one, 0.0, 1.0));
            vec4 b = vec4(shown(c), 1.0) * in_ * u.how.z;
            sum = b + sum * (1.0 - b.a);
        }
        if (u.button.w > 1.5) { // a green point at its edge
            float dot_ = clamp(0.5 - (length(p - one * vec2(13.5, -13.5)) - 4.6 * one), 0.0, 1.0) * u.how.z;
            sum = vec4(shown(vec3(0.20, 0.74, 0.35)) * dot_, dot_) + sum * (1.0 - dot_);
        }
    }
    o = sum;
}

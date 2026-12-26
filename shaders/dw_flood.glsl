// The light that gathers round the two of the beginning (T: seconds) until all is white. Shared by the air (ph_eye.frag) and by all that stands in it.
float blind(float T) { return smoothstep(-37.58, -37.18, T) * (1. - smoothstep(-36.98, -36.74, T)); }
float bigOf(float T) { return smoothstep(-38.3, -37.25, T); } // at the end it fills everything, from the middle outwards
vec3 whiteOf(vec3 c, float T) { return mix(c, vec3(1., .89, .79) * 1.15, blind(T)); }
float flood(float T) { return smoothstep(-48.5, -39., T); }
// c: from their middle, in their heights, y up. First a red glow, then white from the breast on, drawn out into rays like brushed hair.
float rays(float a, float n) { float f = a * n / 6.28318, i = floor(f), k = fract(f); k = k * k * (3. - 2. * k); return mix(fract(sin(mod(i, n) * 91.7 + n) * 4375.5), fract(sin(mod(i + 1., n) * 91.7 + n) * 4375.5), k); }
vec3 gather(vec2 c, float T)
{
    vec2 d = c - vec2(.05, .24); float r2 = dot(d * vec2(.92, 1.), d * vec2(.92, 1.)), r = sqrt(r2), red = pow(smoothstep(-48.8, -42.6, T), 1.5), white = smoothstep(-46.6, -39.2, T), low = dot(c - vec2(.03, -.18), c - vec2(.03, -.18)), big = bigOf(T);
    float a = atan(d.y, d.x) + 3.14159 + r * .5, ray = rays(a, 37.) * .5 + rays(a + r * .3, 83.) * .5, reach = 1. + (ray - .5) * 1.5 * smoothstep(.10, .40, r);
    vec3 warm = vec3(.0115, .0050, .0046) * smoothstep(-55.5, -50., T) * exp(-dot(c, c) * 1.0); // long before that the air near them is a little red
    return (warm + vec3(1., .235, .165) * red * (1. - .55 * white) * (.50 * exp(-r2 / (.12 + .16 * red)) + .30 * exp(-low / .16)) + vec3(1., .235, .155) * smoothstep(-48.5, -38.2, T) * (.12 * exp(-length(c * vec2(.85, 1.)) / .60) + .055)
        + mix(mix(vec3(1., .86, .84), vec3(.92, .94, 1.02), white), vec3(1., .46, .34), smoothstep(.015, .30, r2) * (1. - big)) * white * (.80 * exp(-r2 / (.020 + .13 * white * reach)) + .75 * white * white * exp(-r2 / (.11 * reach)) + (.28 + .75 * smoothstep(-42., -38.4, T)) * white * exp(-low / .055))
        + big * big * (vec3(.78, .88, 1.) * 1.9 * exp(-r2 / (.05 + .42 * big * big)) + vec3(1., .56, .36) * (.34 + .55 * exp(-r2 / 1.6)))
        + vec3(1., .33, .24) * .34 * smoothstep(-42.5, -39.5, T) * exp(-r2 / .55)) * (1. - smoothstep(-37.16, -37.02, T));
}

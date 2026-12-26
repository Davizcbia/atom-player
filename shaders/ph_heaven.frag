#version 440
#extension GL_GOOGLE_include_directive : require
// The second easter egg: the clouds of its sky. They stand still, so they are worked out once for a picture's size and kept (Phoenix::prepare); ph_sky.frag
// lays the stars over them. Where the big ones lie is a few dozen soft blobs (tools/phoenixfit/skyfit.py); how they fray and billow is worked out here.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o; // the clouds' light; how much of the stars is seen there
#include "ph_pose.glsl"
const int BLOBS = 44; const vec4 kBlob[BLOBS] = vec4[BLOBS](vec4(0.620, 0.199, 0.350, 0.280), vec4(1.080, 0.257, 0.350, 0.051), vec4(0.873, 0.263, 0.153, 0.066), vec4(0.543, 0.636, 0.048, 0.350), vec4(0.244, 0.390, 0.092, 0.121), vec4(0.914, 0.668, 0.151, 0.060), vec4(0.777, 0.500, 0.119, 0.031), vec4(0.995, -0.030, 0.115, 0.075), vec4(-0.030, 0.295, 0.091, 0.049), vec4(0.349, 0.039, 0.103, 0.046), vec4(0.707, 0.394, 0.114, 0.032), vec4(0.476, 0.638, 0.133, 0.044), vec4(0.540, 0.306, 0.136, 0.025), vec4(0.130, 0.166, 0.052, 0.073), vec4(0.902, 0.216, 0.029, 0.040), vec4(0.831, 0.134, 0.028, 0.019), vec4(0.373, 0.240, 0.040, 0.022), vec4(0.809, 0.452, 0.054, 0.021), vec4(0.902, 0.400, 0.026, 0.047), vec4(0.709, 0.111, 0.034, 0.081), vec4(0.692, 0.520, 0.035, 0.057), vec4(0.825, 0.306, 0.135, 0.018), vec4(0.640, 0.272, 0.026, 0.018), vec4(0.391, 0.505, 0.037, 0.028), vec4(0.892, 0.091, 0.020, 0.018), vec4(0.094, 0.477, 0.065, 0.036), vec4(0.541, 0.625, 0.020, 0.031), vec4(0.343, 0.391, 0.151, 0.025), vec4(0.533, 0.289, 0.027, 0.018), vec4(0.290, 0.538, 0.024, 0.018), vec4(0.736, 0.233, 0.030, 0.018), vec4(0.734, 0.357, 0.023, 0.018), vec4(-0.077, 0.553, 0.350, 0.057), vec4(0.506, 0.353, 0.042, 0.018), vec4(0.354, 0.160, 0.091, 0.018), vec4(0.789, 0.380, 0.018, 0.018), vec4(0.315, 0.085, 0.036, 0.018), vec4(1.145, 0.666, 0.350, 0.033), vec4(0.365, 0.307, 0.056, 0.018), vec4(0.586, -0.071, 0.217, 0.030), vec4(0.635, 0.603, 0.089, 0.021), vec4(0.710, 0.465, 0.018, 0.018), vec4(0.736, 0.516, 0.018, 0.018), vec4(0.367, 0.370, 0.018, 0.018));
const vec2 kBlob2[BLOBS] = vec2[BLOBS](vec2(1.26, 0.812), vec2(1.57, 0.268), vec2(0.53, -0.274), vec2(-0.23, 0.290), vec2(0.03, -0.250), vec2(-0.55, 0.263), vec2(-0.39, -0.286), vec2(-0.58, 0.206), vec2(0.34, 0.217), vec2(0.00, 0.182), vec2(-0.43, 0.166), vec2(0.03, 0.102), vec2(-0.21, -0.155), vec2(-1.30, -0.127), vec2(1.26, -0.148), vec2(-0.14, 0.292), vec2(-0.27, 0.224), vec2(0.72, 0.145), vec2(-0.82, -0.160), vec2(0.70, -0.088), vec2(-0.55, -0.096), vec2(-0.00, 0.068), vec2(-0.57, -0.136), vec2(-1.00, -0.123), vec2(0.31, -0.146), vec2(0.69, -0.094), vec2(-0.70, -0.112), vec2(0.25, 0.037), vec2(-0.29, 0.118), vec2(-0.61, 0.127), vec2(-0.35, 0.118), vec2(-0.90, -0.121), vec2(1.15, 0.074), vec2(0.01, -0.099), vec2(0.14, -0.073), vec2(0.80, 0.118), vec2(0.83, 0.098), vec2(-0.57, 0.311), vec2(-0.11, -0.082), vec2(0.00, 0.293), vec2(0.67, 0.069), vec2(0.40, -0.106), vec2(0.33, 0.110), vec2(-0.09, 0.096));
const mat2 R2 = mat2(1.6, 1.2, -1.2, 1.6);
float fbm5(vec2 p) { float s = 0., a = .5; for (int i = 0; i < 5; i++) { s += a * vn2(p); p = R2 * p + 7.1; a *= .5; } return s; }
float ridge(vec2 p) { float s = 0., a = .5; for (int i = 0; i < 4; i++) { s += a * (1. - abs(2. * vn2(p) - 1.)); p = R2 * p + 3.7; a *= .5; } return s; }
void main()
{
    vec2 p = (uv * u.a.xy - u.a.xy * .5) / u.a.z + u.eye.xy;
    // The blobs, looked up through a slow swirl: their edges fray like smoke, but nothing in them has an outline.
    vec2 q = p * 6.; vec2 w1 = vec2(fbm5(q + 1.7), fbm5(q + vec2(8.3, 2.8))) - .5, w2 = vec2(fbm5(q * 3.1 + 2. * w1 + 11.), fbm5(q * 3.1 + 2. * w1 + vec2(4.1, 19.))) - .5, s = p + w1 * .030 + w2 * .016 + (vec2(fbm5(p * 42.), fbm5(p * 42. + 9.)) - .5) * .014;
    float b = .170, wide = .170; for (int i = 0; i < BLOBS; i++) { vec4 k = kBlob[i]; float c = cos(kBlob2[i].x), n = sin(kBlob2[i].x); vec2 d = s - k.xy; d = vec2(d.x * c + d.y * n, d.y * c - d.x * n) / (k.zw * 1.30); float q2 = dot(d, d); b += kBlob2[i].y * exp(-.5 * q2); wide += kBlob2[i].y * .52 * exp(-.5 * q2 / 3.2); }
    b = mix(b, wide * .92 + .04, .45); // no hard spots: they lie in a broad, even glow
    float mid = clamp((b - .12) / .8, 0., 1.), half1 = mid * (1. - mid) * 4.;
    // Wisps: fine, drawn out from the upper left to the lower right, frayed; they show most where it is neither dark nor bright.
    vec2 r = mat2(.88, -.47, .47, .88) * p + w1 * .06 + w2 * .035; float wisp = fbm5(r * vec2(7., 19.) + 5.), fray = fbm5(r * vec2(26., 58.) + w2 * 3. + 9.), dust = .6 * fbm5(p * 74. + w2 * 3.) + .4 * fbm5(p * 210. + 3.), thin = pow(ridge(r * vec2(5., 13.) + 2. * w2 + 31.), 2.);
    float soft1 = .35 + .65 * half1; b += (wisp - .5) * (.08 + .46 * soft1) + (fray - .5) * (.05 + .32 * soft1) + (dust - .5) * (.05 + .34 * soft1) + (thin - .30) * .16 * half1 - .02;
    // Fibres drawn across everything, also where it is dark: fine streaks, broken up.
    vec2 f = mat2(.80, -.60, .60, .80) * p + w1 * .10; float fib = fbm5(f * vec2(16., 52.) + w2 * 4.) * .6 + fbm5(f * vec2(44., 130.) + 13.) * .4; b += (fib - .5) * (.12 + .30 * half1);
    b = clamp(b * .90 * mix(.40, 1., smoothstep(-.06, .46, uv.x)) * mix(.82, 1., smoothstep(1.02, .78, uv.x)), .03, 1.02); // darkest to the left, as the fixed camera shows it
    // its colour by how bright it is, read off two recordings (a dull violet blue, never the pure blue of a lamp)
    vec3 v = vec3(mix(.040, .180, pow(b, 1.25)), mix(.068, .350, pow(b, 1.18)), .140 + .700 * pow(b, .92)); v = mix(v / 12.92, pow((v + .055) / 1.055, vec3(2.4)), step(.04045, v));
    float light = smoothstep(.70, 1.02, b + .5 * (wisp - .5)) * smoothstep(.40, .75, wisp + .4 * (fray - .5)); vec3 c = v + vec3(.030, .060, .100) * light;
    // Star dust: the finest ones, too far away to be seen moving, in drifts. The nearer ones come from em_star.comp.
    float px = fwidth(p.x), drift = .22 + 1.5 * smoothstep(.36, .68, fbm5(p * 8. + w1 + 17.)), dots = 0.;
    for (int k = 0; k < 3; k++) { float n = k == 0 ? 95. : k == 1 ? 170. : 290.; vec2 g = p * n + float(k) * 31.7, i = floor(g); vec4 h = vec4(h21(i), h21(i + 71.3), h21(i + 141.9), h21(i + 211.1)); if (h.z * 1.05 > drift) continue; float d = length(g - i - .15 - .7 * h.xy) / n / px, R = .62 + .35 * pow(h.w, 6.); dots += exp(-d * d / (R * R)) * (k == 0 ? .95 : k == 1 ? .60 : .34) * (.15 + .85 * h.w * h.w); }
    c += mix(vec3(.55, .76, 1.), vec3(.25, .55, 1.), fract(b * 7.)) * dots * .55 * mix(1., .55, smoothstep(.45, 1., b));
    float thin1 = mix(1., .80, smoothstep(.5, .95, b)); o = vec4(c, thin1);
}

// The light tube is added up as one number, how much light there is (the picture's fourth channel). Here that becomes a colour: a
// little is deep blue, more is cyan, more still pale yellow, and where all of it runs together peach.
const vec4 kRamp[10] = vec4[](vec4(0.), vec4(.0, .017, .110, .25), vec4(.0003, .044, .290, .5), vec4(.001, .105, .690, 1.), vec4(.012, .200, 1.08, 1.5),
    vec4(.055, .600, 1.42, 2.2), vec4(.130, 1.36, 1.38, 3.), vec4(.80, 1.75, 1.00, 4.), vec4(1.25, 1.78, .84, 5.4), vec4(2.10, 1.05, .62, 9.5));
// Inside the tube the same light is seen as blue with clear blue gaps, sky blue, then a pale mint and cream only in the thinnest lines.
const vec4 kRampIn[10] = vec4[](vec4(0.), vec4(.0, .015, .095, .25), vec4(.0003, .036, .300, .5), vec4(.002, .090, .840, 1.), vec4(.010, .170, 1.50, 1.5),
    vec4(.055, .400, 1.78, 2.2), vec4(.050, 1.02, 2.40, 3.), vec4(.42, 1.90, 2.00, 4.), vec4(1.35, 2.40, 1.55, 5.4), vec4(2.10, 1.60, 1.10, 9.5));
vec3 rampIn(float d)
{
    if (d <= .0005) return vec3(0.);
    for (int i = 0; i < 9; i++) if (d < kRampIn[i + 1].w) return mix(kRampIn[i].rgb, kRampIn[i + 1].rgb, (d - kRampIn[i].w) / (kRampIn[i + 1].w - kRampIn[i].w));
    return kRampIn[9].rgb;
}
vec3 ramp(float d)
{
    if (d <= .0005) return vec3(0.);
    for (int i = 0; i < 9; i++) if (d < kRamp[i + 1].w) return mix(kRamp[i].rgb, kRamp[i + 1].rgb, (d - kRamp[i].w) / (kRamp[i + 1].w - kRamp[i].w));
    return kRamp[9].rgb;
}
vec3 ramp(float d, float in_) { return in_ <= 0. ? ramp(d) : in_ >= 1. ? rampIn(d) : mix(ramp(d), rampIn(d), in_); }
// The half of the rings that is on the viewer's side passes in front of the planet, and where it is bright the planet is hidden behind it.
float hides(float d) { return 1. - .22 * smoothstep(.0, .7, d) - .66 * smoothstep(1.3, 3.4, d); }

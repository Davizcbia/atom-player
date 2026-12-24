// The planet (film_body.frag): a ball in space seen by a pinhole camera. Its ground is NASA's Blue Marble map; clouds, their
// thickness and shadows, the air and the light are worked out here.
vec2 mapAt(vec3 d) { return vec2(atan(d.z, d.x) / TAU + .5, acos(clamp(d.y, -1., 1.)) / PI); }
vec4 cloudAt(vec3 d, float lod) { vec4 k = textureLod(cloud, d, lod); k.r = smoothstep(.36, .98, k.r); return k; } // (r: only the thick of it)
float heightOf(vec4 k) { return max(k.r, .55 * k.g); }
// c: the ball's middle (its radius 1), rot: its own turning, L: to the sun, all in the camera's space (x right, y down, z away).
// Gives the light and, in a, how much of what lies behind it hides.
// The light round the planet in the opening. x: how far from its edge (an angle).
vec3 openingFar(float x, float T) { return vec3(.040, .085, .150) * mix(1., 1.35, smoothstep(18., 26., T)) * exp(-x / .11) + vec3(.016, .021, .030) * mix(.45, 1., smoothstep(15., 24., T)) * exp(-x / .30); } // the wide haze alone
vec3 openingAir(float x, float T)
{
    float w = mix(mix(.112, .066, smoothstep(14.4, 18., T)), .0190, smoothstep(18., 29., T));
    return mix(vec3(.09, .34, 1.06), vec3(.150, .330, 1.02), smoothstep(18., 27., T)) * exp(-pow(x / w, mix(1.8, 2.5, smoothstep(18., 27., T)))) * mix(1.35, .95, smoothstep(14.4, 18., T)) + openingFar(x, T);
}
// While the show flies over it (0:39 to 1:48): what the sea and the thick of the cloud look like from the dark side to where the sun stands, five
// steps each. How far along a place is goes with s, its way towards the right (at first the upper, later the lower); where and how quickly it turns light changes on the way.
const vec3 kSea[5] = vec3[](vec3(.009, .023, .058), vec3(.030, .084, .200), vec3(.122, .290, .560), vec3(.245, .575, 1.320), vec3(.600, 1.010, 1.686));
const vec3 kWhite[5] = vec3[](vec3(.034, .060, .163), vec3(.214, .355, .717), vec3(.517, .799, 1.360), vec3(1.267, 1.429, 1.738), vec3(1.920, 1.780, 1.794));
vec3 five(vec3 a[5], float l) { l = clamp(l, 0., 1.) * 4.; int i = min(int(l), 3); return mix(a[i], a[i + 1], l - float(i)); }
const vec4 kFlight[15] = vec4[](vec4(46., .54, 1.45, .05), vec4(50., .46, 1.45, .10), vec4(55., .17, 1.40, .16), vec4(61., -.13, 1.45, .16), vec4(65., -.02, 1.45, .14), vec4(69., .10, 1.40, .10), vec4(74., .10, 1.15, .40), vec4(78., .25, 1.55, .0), vec4(82., .22, 1.60, .02), vec4(86., .29, 1.70, .02), vec4(92., .30, 1.60, .04), vec4(99., .46, 1.05, .10), vec4(104.5, .55, .70, .24), vec4(106.4, .10, .70, .52), vec4(109., .16, .70, .44)); // when; where it is half light; how quickly; the least
vec3 flight(float T) { int i = 0; while (i < 13 && T > kFlight[i + 1].x) i++; return mix(kFlight[i].yzw, kFlight[i + 1].yzw, smoothstep(kFlight[i].x, kFlight[i + 1].x, T)); }
// What the cloud map is too coarse for: the same torn cloud on and on, every size from broad wisps down to the pixel (about -.5 .. .5).
float ripple(vec3 p, float foot)
{
    float s = 0., a = .40, f = 23.; p *= f; for (int i = 0; i < N(7); i++) { float on = smoothstep(.70, .25, foot * f); if (on <= 0.) break; s += a * on * (vn3(p + float(i) * 5.3) - .5); p = R3 * p * 2.03; f *= 2.03; a *= .70; }
    return s;
}
vec3 q8_(vec3 d) { return d + .012 * (vec3(vn3(d * 26.), vn3(d * 26. + 9.), vn3(d * 26. + 17.)) - .5) + .004 * (vec3(vn3(d * 88.), vn3(d * 88. + 9.), vn3(d * 88. + 17.)) - .5); }
vec3 flown(vec3 td, vec3 n, vec3 Lt, float mu, float foot, float T)
{
    float approach = 1. - smoothstep(45.,52.,T);
    float crossing = smoothstep(57.,68.,T) * (1. - smoothstep(79.,84.,T));
    float slant = smoothstep(83.,88.,T) * (1. - smoothstep(94.,100.,T));
    vec3 F = flight(T);
    float soft = 1.25 * approach + .7 * smoothstep(83.,88.,T) + .25 * slant;
    float lod = max(0., log2(foot * 2048. * .58)) + soft;
    vec4 k = textureLod(cloud, td, lod); vec4 near_ = textureLod(cloud, td + Lt * .0030, lod + .3), next = textureLod(cloud, td + Lt * .0085, lod + 1.);
    float thick = k.r, h0 = k.r + .55 * k.g, rise = h0 - (near_.r + .55 * near_.g), over = max(next.r + .55 * next.g - h0, 0.); // the side turned to the light is bright, what stands in front of it throws a shadow
    float way_ = mix(-.60, .72, smoothstep(47., 61., T)), s = n.x * cos(way_) + n.y * sin(way_), wide = textureLod(cloud, td, 5.5).r, l = .5 + (s - F.x) * F.y + .34 * max(wide - .5, -.06) + .10 * (vn3(td * 7.) - .5); l = max(l, F.z) + .34 * smoothstep(55., 50., T) * smoothstep(.62, .12, mu); // (before it flies in, all of its edge is lit)
    // Sunlight first skims the top of the disc, then swings down the right.
    l = mix(l, .55 + 1.18 * (dot(n.xy,vec2(.54,-.84)) - .68) - .19 * mu + .23 * (wide - .45), approach);
    // Finer cloud than the map holds, and how it is lit: the side towards the sun bright, the other in shade.
    vec3 bent = td + .024 * (vec3(vn3(td * 11.), vn3(td * 11. + 9.), vn3(td * 11. + 17.)) - .5) + .0075 * (vec3(vn3(td * 37.), vn3(td * 37. + 9.), vn3(td * 37. + 17.)) - .5), long_ = vec3(1., 1.7, 1.);
    float fine_ = smoothstep(108., 103., T);
    // At closest approach the high octaves disappear into the haze.
    float filterFoot = max(foot, .004 * (1. - fine_) * (1. - fine_));
    float r0 = ripple(bent * long_, filterFoot), r1 = ripple((bent + Lt * max(.0032, 1.8 * foot)) * long_, filterFoot), relief = clamp((r0 - r1) * 2.6, -.6, .6) * fine_ * mix(1., .7, smoothstep(61., 68., T)); r0 *= fine_ * mix(1., .62, smoothstep(61., 68., T));
    float diffuse = .62 * approach + .16 * slant;
    r0 *= 1. - diffuse;
    relief *= 1. - diffuse;
    // Broad masses of cloud and wide clear stretches between them, drawn out along the wind.
    float m1 = fbm3(bent * vec3(2.6, 5.2, 2.6) + 5., N(4)) + .55 * r0, mass = smoothstep(.36, .66, m1);
    // Later on a stretch or two of it has broken up into small lumps with dark gaps between them.
    float broken = smoothstep(64., 70., T) * (1. - smoothstep(82.,92.,T));
    if (broken > 0.) broken *= smoothstep(.27,.58,fbm3(td * 3.1 + 31., N(3)));
    float lumps = 1.;
    if (broken > 0.) {
        vec3 wind = bent * vec3(104.,167.,104.);
        float l1 = vn3(wind), l2 = vn3(wind * 2.42 + 7.);
        float tops = .63 * l1 + .37 * l2 + .40 * r0;
        lumps = smoothstep(.39,.69,tops);
        relief += broken * (.27 * (lumps - .5) + .24 * (l1 - l2));
    }
    float clear8 = smoothstep(90., 98.5, T); // from here on the sky is clear: blue sea under wide soft veils, and only here and there a knot of cloud
    thick = sat(thick * mix(1., .72 + .40 * mass, fine_) + 1.05 * r0 * smoothstep(.0, .25, thick) * smoothstep(1.05, .75, thick)); k.g *= mix(1., clamp(.62 + 1.5 * r0, .05, 1.1), fine_);
    // Later on whole stretches lie in shade, others in full light.
    float deepen = smoothstep(58., 66., T) * smoothstep(98., 90., T), stretch_ = T > 58. && T < 100. ? fbm3(td * 1.7 + 3., N(3)) - .44 : 0.; l += deepen * (1.05 * stretch_ + .07 * smoothstep(78., 72., T)); l = max(l, F.z * mix(1., .55, deepen));
    l = mix(l, .53 + (s - .18) * 1.15 + .33 * stretch_, .51 * slant);
    float few = smoothstep(95., 101.5, T), veil = smoothstep(87., 92., T) * smoothstep(98.5, 95., T); thick *= mix(1., smoothstep(.50, 1., thick), .90 * few); // towards the end the sky clears, before that a thin veil lies over everything
    float cover = 1. - (1. - .98 * pow(thick, 1.08)) * (1. - k.g) * (1. - .20 * k.a);
    // Thin cloud lies nearly everywhere, the sea is seldom bare.
    { float sheet_ = (1. - .86 * clear8) * sat(.10 + .95 * mass + 1.5 * r0) * mix(1., .15 + 1.1 * lumps, .85 * broken); cover = 1. - (1. - cover * mix(1., .35 + .7 * lumps, .8 * broken)) * (1. - fine_ * mix(.50, .66, smoothstep(52., 60., T)) * sheet_); cover = sat(cover); } // thin cloud nearly everywhere: the sea is seldom bare
    cover = max(cover, .92 * smoothstep(70., 62., T) * smoothstep(.10, .55, s + .5 * (k.r - .45) + .25 * (k.b - .5)) * smoothstep(mix(.95, .62, smoothstep(47., 55., T)), .20, mu)); // on the sun's side, low at the edge, one bright bank
    { float bank_ = smoothstep(60., 67., T) * mix(1., .35, smoothstep(78., 85., T)) * smoothstep(100., 94., T) * smoothstep(.42, .86, l + .55 * (m1 - .47)); cover = max(cover, bank_ * sat(.80 + 1.3 * r0)); } // towards the sun it closes into one bright bank
    cover *= 1. - broken * .64 * (1. - lumps);
    vec3 sea = five(kSea, l) * (1. - .22 * smoothstep(.02, .50, over) * (1. - cover)), white = five(kWhite, l + .24 * (1. - l) * smoothstep(.02, .30, l) + .06 * (thick - .5));
    float body = .20 + .80 * max(thick, k.g) + 1.1 * (k.b - .5) + .8 * clamp(rise, -.25, .25) + 1.15 * relief; white *= mix(vec3(.50, .62, .76), vec3(1.08), smoothstep(.10, .80, body));
    sea = mix(sea, five(kWhite, l + .1) * .82, (.42 * veil + .16 * few) * smoothstep(.2, .8, wide + .2 * k.b)); sea *= mix(vec3(1.), vec3(.98, .90, .76), fine_); if (clear8 > 0.) { float v8 = fbm3((td + .05 * (vec3(vn3(td * 4.), vn3(td * 4. + 9.), vn3(td * 4. + 17.)) - .5)) * vec3(2.3, 7.5, 2.3) + 9., N(5)), veil8 = smoothstep(.30, .72, v8 + .22 * (l - .5)); sea = mix(sea, mix(vec3(.085, .255, .72), vec3(.62, .88, 1.42), veil8 * veil8) * (.34 + 1.10 * clamp(l, 0., 1.)), .92 * clear8); } white *= 1. + .42 * relief; vec3 c = mix(sea, white, cover);
    // Then, low over it, a deck of bright haze with broad grey shadows in it, warm where it is thickest.
    float deck = smoothstep(103.2, 105.4, T) * smoothstep(110.4, 109.2, T); if (deck > 0.) {
        float f_ = fbm3(td * vec3(4.2, 8., 4.2) + .8 * vec3(wide, k.b, 0.), N(5)), broad = smoothstep(.33, .60, f_ + .10 * (k.b - .5)), lump = smoothstep(.565, .68, fbm3(td * vec3(8., 11., 8.) + 17. + .8 * f_, N(5)) + .06 * (k.b - .5)) * smoothstep(-.10, .45, n.y);
        c = mix(c, mix(vec3(.10, .20, .44), mix(vec3(.50, .80, 1.45), vec3(1.10, 1.42, 1.80), smoothstep(105., 106.6, T)), broad) * (.86 + .28 * k.b), .82 * deck * (1. - .55 * smoothstep(.5, .95, k.r))); c = mix(c, vec3(2.05, 1.36, 1.12), .60 * deck * lump * smoothstep(104.8, 106., T) * smoothstep(108.6, 107.4, T) * smoothstep(-.35, .35, n.y - .5 * n.x)); cover *= 1. - deck; float dark8 = smoothstep(.34, .58, fbm3((td + .06 * (vec3(vn3(td * 6.), vn3(td * 6. + 9.), vn3(td * 6. + 17.)) - .5)) * vec3(2.4, 4.4, 2.4) + 40., N(6))); c *= mix(1., .34 + .76 * dark8, .9 * deck); }
    float peach = smoothstep(.80, 1.12, l + .26 * (thick - .4) + .20 * (wide - .5) + .06 * (k.b - .5) + smoothstep(58., 66., T) * (.95 * r0 + mix(.45, 1.3, smoothstep(76., 84., T)) * (m1 - .47) - mix(.07, .30, smoothstep(76., 84., T) * smoothstep(99., 93., T)))) * smoothstep(.25, .75, cover); c = mix(c, vec3(2.30, 1.15, .78) * (.88 + .20 * k.b) * (1. + mix(.55, .18, smoothstep(76., 84., T)) * relief), .94 * peach * (1. - .72 * clear8));
    // the air before it, thicker towards the edge
    c *= mix(1., mix(.58, 1.06, smoothstep(.10, .62, l)), .8 * smoothstep(54., 62., T) * smoothstep(100., 92., T)); if (clear8 > 0.) { float side8 = dot(n.xy, vec2(.55, .62)), wide8 = fbm3(td * vec3(1.5, 2.6, 1.5) + 13., N(4)); c *= mix(1., clamp(.52 + .62 * smoothstep(-.55, .60, side8) + 1.05 * (wide8 - .47), .30, 1.14), clear8); } // (dark away from the sun, and in wide soft shadows)
    float air = 1. - exp(-.080 / (mu + .04)); c = mix(c, vec3(.66, .92, 1.66) * (mix(mix(.22, .50, smoothstep(52., 60., T)), .20, smoothstep(74., 78.5, T)) + mix(.75, 1.05, smoothstep(74., 78.5, T)) * smoothstep(-.15, .75, l)), .82 * air); c += (vec3(.50, .62, .80) * exp(-mu * 9.) + vec3(.34, .44, .62) * exp(-mu * 4.6) * smoothstep(44., 50., T)) * smoothstep(-.1, .8, l); // (the lit air along its edge, broad and soft)
    c *= mix(vec3(1.), vec3(.22, .36, .80), smoothstep(108.2, 109.2, T)) * mix(1., .012, smoothstep(108.7, 110.2, T)); // the light goes, first the red of it
    { float k6 = .85 * smoothstep(53., 59., T) * smoothstep(109., 107.6, T), g6 = dot(c, vec3(.3, .5, .2)); c *= mix(vec3(1.), mix(vec3(.46, .54, .66), vec3(1.10), smoothstep(.26, 1.08, g6)), k6); } // (deep sea, white cloud: nothing milky between them)
    c = mix(c, c * vec3(1.05, .97, .99) + vec3(.012, .006, .020), smoothstep(52.5, 48., T)); // (from outside, through the tube's light, a little violet)
    // Cloud tops seen through a longer column of air towards the limb.
    float path = 1. - exp(-.27 / (mu + .12));
    vec3 sky = mix(vec3(.042,.092,.25),vec3(.74,1.32,2.05),smoothstep(.04,.95,l));
    c = mix(c,sky, approach * (.10 + .38 * path) + crossing * (.07 + .54 * path));
    c = mix(c, mix(vec3(.068,.16,.36), vec3(.94,1.42,1.97),
        smoothstep(-.58,.67,s + .16 * (mass - .5))), slant * (.02 + .15 * path));
    c = mix(c, mix(vec3(.155,.32,.68),vec3(.80,1.19,1.67),
        smoothstep(-.45,.73,s + .38 * (mass - .5))), .14 * deck);
    c *= mix(vec3(1.),vec3(.20,.31,.57),approach * smoothstep(.31,.95,mu));
    float warmTops = smoothstep(.50,.96,s) * smoothstep(.35,.86,cover + .22 * r0);
    c = mix(c,vec3(2.15,1.37,.93) * (.9 + .2 * k.b),.80 * slant * smoothstep(.22,.80,warmTops + .30 * smoothstep(.42,.85,s + .5 * (mass - .5))));
    // Until the camera swings round, the cloud over its top and down its right side lies in warm light, as it did before the drop.
    if (approach > 0.) { float cap9 = dot(n.xy, vec2(.46, -.86)) + .26 * (fbm3(bent * vec3(3.4, 6., 3.4) + 12., N(5)) - .47) + .10 * (mass - .5); c = mix(c, vec3(2.10, 1.36, .97) * (.88 + .20 * k.b + .25 * relief), .88 * approach * smoothstep(.755, .925, cap9)); }
    // Close to the night the low sun still catches the thickest banks, down towards it.
    float low9 = smoothstep(103.,105.,T) * (1. - smoothstep(107.9,108.8,T)) * smoothstep(.30,.72,n.y - .15 * n.x) * smoothstep(.40,.78,.50 * mass + .50 * fbm3(bent * vec3(6.,9.,6.) + 21., N(5)) + .25 * r0);
    return mix(c,vec3(2.02,1.34,1.05),.66 * low9);
}
// Before the recording: half in the dark. Where day turns to night the air shines a clear blue, and the tops of the clouds catch the light first; the dark side is a deep blue, not black.
vec3 halfLit(vec3 td, vec3 n, vec3 Lt, float mu, float mu0, float foot)
{
    vec3 bent = td + .024 * (vec3(vn3(td * 11.), vn3(td * 11. + 9.), vn3(td * 11. + 17.)) - .5) + .0075 * (vec3(vn3(td * 37.), vn3(td * 37. + 9.), vn3(td * 37. + 17.)) - .5), long_ = vec3(1., 1.7, 1.);
    float r0 = ripple(bent * long_, foot), r1 = ripple((bent + Lt * max(.0040, 1.8 * foot)) * long_, foot), relief = clamp((r0 - r1) * 2.3, -.6, .6), mass = smoothstep(.36, .62, fbm3(bent * vec3(2.6, 5.2, 2.6) + 5., N(4)) + .55 * r0);
    vec4 k = textureLod(cloud, td, max(0., log2(foot * 2048. * .58))); float cover = sat(1.05 * k.r * (.45 + .75 * mass) + .38 * mass + .55 * r0), low = 1. - smoothstep(.0, .55, mu0);
    float l = mu0 + .16 * low * (cover - .55) + .22 * relief * low, day_ = smoothstep(-.06, .46, l), dusk_ = smoothstep(-.26, .04, l) * (1. - smoothstep(.02, .46, l));
    vec3 c = mix(vec3(.17, .50, 1.22), vec3(1.34, 1.48, 1.62) * (1. + .30 * relief), sat(.12 + 1.05 * cover)) * day_ * (.30 + .85 * day_);
    c += vec3(.010, .150, .78) * dusk_ * (.35 + 1.2 * cover * cover) + vec3(.0030, .026, .118) * (1. - day_);
    float air = 1. - exp(-.070 / (mu + .05)); c = mix(c, vec3(.74, 1.08, 1.62) * day_ + vec3(.010, .080, .36) * (1. - day_), .78 * air);
    return c + vec3(.22, .44, .95) * pow(1. - mu, 5.) * (.22 + .9 * day_);
}
vec4 globe(vec3 ray, vec3 c, mat3 rot, vec3 L, float T, float day, float warm, float air, float night, float hot, float wide, float all, vec4 more, float own, float reach_, float blur)
{
    float dist2 = dot(c, c), b = dot(ray, c), h2 = dist2 - b * b; // the ray passes the middle at sqrt(h2)
    float dist = sqrt(dist2), px = length(vec2(dFdx(b / dist), dFdy(b / dist)));
    float ang = acos(clamp(b / dist, -1., 1.)), alpha = asin(clamp(1. / dist, 0., 1.)), x = (ang - alpha), e = fwidth(ang) * .75;
    float inside = smoothstep(e, -e, x);
    float entry = smoothstep(124.1,124.55,T) * (1. - smoothstep(152.4,153.,T));
    vec3 side = normalize(ray - c * (b / dist2)); // from the ball's middle towards this point of its edge
    float toSun = dot(side, normalize(L - c * dot(L, c) / dist2)); // -1 the far side of the edge, 1 where the sun is
    vec3 col = vec3(0);
    float nearT = sqrt(max(dist2 - 1., 1e-4)); // how far the edge is
    // the air above the edge: a thin bright line, then blue fading into black
    float xo = max(x, 0.) * nearT; // height above the ground, planet radii
    float lit = mix(smoothstep(-.75, .75, toSun + .9 * max(0., -L.z)), 1., .35 * all);
    vec3 halo = (vec3(.62, .82, 1.15) * exp(-xo / .0042) * .85 + (vec3(.10, .36, 1.15) * exp(-xo / .016) * .95 + vec3(.02, .11, .52) * exp(-xo / .055) * .55) * air) * lit * min(day, 1.6);
    float pre = smoothstep(38.94, 38.84, T) * smoothstep(9., 11., T), xr = max(x, 0.) * u.ball.w / .55; // (as wide in the picture through any lens) in the opening: an even blue band round it, then a grey haze far up into the dark
    halo *= 1. - .72 * pre * smoothstep(17., 26., T); // (the even band alone, no second glow round it)
    halo += mix(vec3(.13, .35, 1.18) * exp(-xr / .066) * .9 + vec3(.055, .105, .23) * exp(-xr / .16), openingAir(xr, T), pre) * wide;
    if (T < 0.) { float q = max(x, 0.) / alpha, side_ = mix(.38 + .62 * smoothstep(-.9, .7, toSun), 1., smoothstep(-31.6, -28.8, T)); // wide blue light all round it, fullest on the lit side
        halo = (vec3(.50, .78, 1.30) * exp(-q / .022) + (vec3(.030, .230, 1.02) * exp(-q / .20) * .85 + vec3(.012, .090, .40) * exp(-q / .62) * .62 + vec3(.004, .024, .085) * exp(-q / 1.9)) * more.w * 2.2) * side_; }
    halo *= mix(vec3(1.), vec3(.62, .80, 1.42) * mix(.45, 1., exp(-xr / .10)), smoothstep(10.6, 12.2, T) * smoothstep(17.6, 15.6, T)); // (while the moon slides off it: two deep blue lights beside the moon, the sky beyond them dark)
    halo += vec3(.10, .20, .52) * exp(-xo / .020) * lit * smoothstep(44., 48., T) * smoothstep(104., 98., T);
    { float late_ = smoothstep(17.5, 28., T); halo += mix(vec3(.014, .235, 1.30) * .95, vec3(.085, .270, 1.25), late_) * exp(-pow(xo / mix(.127, .062, late_), mix(2.1, 2.9, late_))) * more.z; } // before the drop the air stands thick and blue round it
    if (inside > 0.) {
        float hush_ = T < 0. ? 0. : more.w * mix(1., .28, smoothstep(83., 87., T) * smoothstep(107., 103.5, T)); // how much the lit haze close by hides
        float disc = max(1. - h2, 0.), tt = b - sqrt(disc); vec3 n = normalize(ray * tt - c), v = -ray; float mu = max(dot(n, v), 0.);
        vec3 td = rot * n; float mu0 = dot(n, L); vec3 Lt = L - n * mu0; Lt = rot * (Lt / max(length(Lt), 1e-3));
        float foot = fwidth(ang) * nearT / max(sqrt(mu), .22); // how much ground a pixel covers
        float lod = max(0., log2(foot * 2048. * .62)) + 2.6 * max(hush_, blur);
        // The clouds drift over the ground: two moments of a slow shear, crossfaded.
        float fa = fract(T * .02), fb = fract(T * .02 + .5), wa = 1. - abs(2. * fa - 1.); float sh = .050 * cos(td.y * 7.);
        float ca = cos(sh * (fa - .5)), sa = sin(sh * (fa - .5)), cb = cos(sh * (fb - .5)), sb = sin(sh * (fb - .5));
        vec3 da = vec3(ca * td.x + sa * td.z, td.y, ca * td.z - sa * td.x), db = vec3(cb * td.x + sb * td.z, td.y, cb * td.z - sb * td.x);
        vec4 k = mix(cloudAt(db, lod), cloudAt(da, lod), wa);
        float all_r = own > 0. || night > 0. ? mix(textureLod(cloud, db, lod).r, textureLod(cloud, da, lod).r, wa) : 0.; // all of it, thin as well
        // Seen from close by there is still more to see than the map holds.
        float close = smoothstep(.0016, .0004, foot) * (1. - .8 * max(hush_, blur)); if (close > 0. && day > .001) { float f = fbm3(td * 420., N(4)) - .47, f2 = fbm3(td * vec3(150., 210., 150.) + 5., N(3)) - .47; k.r = sat(k.r + close * (.55 * f + .30 * f2) * smoothstep(.02, .35, k.r) * (1.15 - k.r)); k.g = sat(k.g + close * .5 * f * k.g); all_r += close * (.16 * f + .08 * f2); }
        vec3 low = vec3(more.xy, -sqrt(max(1. - dot(more.xy, more.xy), .01))); float turned = dot(n, low), litside = smoothstep(.45, 1., turned) * (1. - .8 * all); // where the sun stands high the thin cloud lights up and closes the gaps
        float h = heightOf(k), thick = 1. - exp(-(k.r * 1.9 + k.g * 2.0 + litside * (.10 + 1.3 * k.a + 1.1 * k.r))), cover = sat(thick + mix(.24, .85, litside) * k.a * (1. - thick)); cover = mix(cover, .50 + .50 * smoothstep(.1, .9, cover), .75 * hush_);
        float hazy = 0.;
        if (own > 0.) { // a second sheet of thin cloud, higher up, drifting its own way; and thin cloud spread wide round the thick
            vec4 soft_ = cloudAt(da, max(lod, 3.) + 1.8), hi = cloudAt(vec3(db.z * .8 - db.x * .6, -db.y, db.z * .6 + db.x * .8), lod);
            float wetter = sat(.18 + 1.5 * soft_.r), high = (1. - exp(-(.95 * hi.r + .55 * hi.a))) * wetter, hush = sat((1.05 * soft_.r + .30 * soft_.a) * (.55 + .9 * k.a) + .55 * k.a * k.a);
            float c1 = 1. - (1. - .97 * pow(sat(all_r * 1.22 - .16), 1.7)) * (1. - mix(.80, .34, smoothstep(58., 63., T) * smoothstep(78., 75., T)) * k.g);
            cover = mix(cover, 1. - (1. - c1) * (1. - .62 * high) * (1. - mix(.34, .66, litside) * hush), own); k.b = mix(k.b, .5 * (k.b + hi.b), .5 * high);
            if (hush_ > 0.) { vec4 far1 = cloudAt(da, 6.), far2 = cloudAt(vec3(db.z, -db.y, db.x), 5.); hazy = sat(.9 * far1.r + .6 * far2.r + .3 * far2.a); } }
        if (day > .001) {
        // Once the flyover covers the day side, skip the fully hidden
        // sunrise pass. Keep its lighting inputs during both transitions.
        float fly = max(.80 * smoothstep(35.6, 38.4, T), smoothstep(38.80, 38.96, T)); // (the clouds of the first drop are there beforehand: nothing is exchanged in the flash)
        float s = dot(n.xy, normalize(more.xy)) + reach_ + .10 * (vn3(td * 2.6 + 9.) - .5);
        float up = smoothstep(-.45, .80, s), f3 = 1., hot3 = 0.;
        float dawn_ = smoothstep(14.3, 15., T) * smoothstep(18., 16.6, T);
        vec3 c3 = vec3(0.);
        if (own < 1. || fly < 1.) {
        // Light through the cloud from the sun's side: what stands between darkens it; the side turned to the sun is bright.
        float shade = 0., rise = 0.; float slant = mix(1.6, .45, sat(mu0));
        for (int i = 0; i < 4; i++) { float s = .0040 * pow(2.2, float(i)); float hh = heightOf(cloudAt(da + Lt * s, max(lod, 1. + float(i) * .8))); shade += max(hh - h - s * 2., 0.) * (.55 - .08 * float(i)); if (i < 2) rise += (h - hh) * .5; }
        float shadow = heightOf(cloudAt(td + Lt * .010 * slant, max(lod, 1.))); // the cloud's shadow on the ground beside it
        float form = clamp(.96 + .35 * rise * slant - .34 * shade * slant, .55, 1.2) * mix(.80, 1.14, k.b) * mix(.78, 1.05, smoothstep(.10, .85, k.r + .6 * k.g));
        float sun = smoothstep(-.12, .24, mu0) * (.13 + 1.35 * pow(sat(mu0), 1.45)), dusk = smoothstep(-.12, .02, mu0) * (1. - smoothstep(.02, .34, mu0));
        // ground and sea
        vec2 m = mapAt(td); vec2 gx = dFdx(m), gy = dFdy(m); if (abs(gx.x) > .5) gx.x -= sign(gx.x); if (abs(gy.x) > .5) gy.x -= sign(gy.x);
        vec3 g = textureGrad(ground, m, gx, gy).rgb; g *= g * (.7 + .3 * g); float sea = smoothstep(.02, .10, g.b - g.r * 1.15); g = mix(g * 1.35, vec3(.010, .034, .085) + g * .75, sea);
        g = mix(g, vec3(.055, .085, .13), .55);
        vec3 half_ = normalize(L + v); float glint = pow(max(dot(n, half_), 0.), 90.) * sea * .9 + pow(max(dot(n, half_), 0.), 14.) * sea * .10;
        g = mix(g, vec3(dot(g, vec3(.3, .6, .1))) * vec3(.8, .95, 1.1), .80); // seen through much air
        vec3 land = (g * .62 + vec3(.010, .044, .112)) * (1. - .62 * smoothstep(.03, .6, shadow)) * sun * 1.35 + glint * vec3(1., .93, .80) * sun * (1. - .8 * shadow);
        // clouds: white, the shaded sides blue from the sky, warm where the sun is low
        vec3 cl = mix(vec3(.34, .48, .78), vec3(1.02, 1.05, 1.10), sat(form * .95 - .12)) * form;
        cl *= sun * .92; cl = mix(cl, cl * vec3(1.25, .82, .55), dusk * .8);
        cl += vec3(.036, .080, .19) * smoothstep(-.2, .3, mu0) * .6;
        // the air in front of it all, thicker towards the edge; it takes the sun's side
        float path = 1. / (mu + .085), hazeA = 1. - exp(-.075 * path); vec3 sky = mix(vec3(.12, .30, .92), vec3(.52, .74, 1.12), pow(1. - mu, 5.)) * smoothstep(-.25, .45, mu0);
        col = mix(land, cl, cover); col = mix(col, sky, hazeA * .80); col += sky * hazeA * .13;
        // the side towards the sun in peach, as at the show: the thick cloud there
        float at_ = turned + .10 * (cover - .6) + .26 * (vn3(td * 5. + 2.) - .5) + .10 * (vn3(td * 19.) - .5), peach = smoothstep(0., .3, warm) * smoothstep(mix(1.02, .80, warm), mix(1.10, .98, warm), at_) * smoothstep(.15, .6, cover);
        col = mix(col, vec3(.46, .68, 1.02), .42 * litside); // much lit air before it on that side
        col *= mix(1., mix(.26, 1.36, smoothstep(.08, .95, turned)), .85 * (1. - .9 * all)); // brightest there, sinking into the dark away from it
        float gl = dot(col, vec3(.3, .6, .1)); col = mix(col, vec3(1.75, 1.02, .80) * (.35 + .75 * gl) * mix(1., 1.25, warm), min(peach, 1.) * .85);
        float rimc = more.z * smoothstep(.78, .56, mu + .22 * (vn3(td * 6.) - .5) + .10 * (vn3(td * 21.) - .5)); col = mix(col, vec3(1.38, .80, .56), rimc * .85);
        // away from the sun it sinks into a violet haze
        col = mix(col, vec3(.032, .055, .115) * (.6 + 1.2 * cover) * day, .62 * all * smoothstep(.62, .0, mu0));
        col += vec3(.30, .48, .85) * pow(1. - mu, 5.) * mix(smoothstep(-.1, .5, mu0), 1., .35 * all) * .9;
        col *= day * 1.42;
        // During the first drop: numbers taken straight from what the show's screen gave. The clouds are lit some five times stronger on the
        // sun's side than away from it, the air before the sea some forty times: there a pale blue veil lies over all of it.
        if (own > 0.) {
            // s: 1 on the side towards the sun, -1 on the other
            float hz = 1.08 * pow(smoothstep(-.04, .84, s), 1.6);
            // the sun's side is overcast with thin torn cloud while the tube is near
            float sunny = smoothstep(38.7, 39.5, T) * smoothstep(77.5, 74., T) * (1. - more.z) * (1. - .62 * smoothstep(48.5, 51.5, T) * smoothstep(63.5, 60., T)), early = smoothstep(45., 42.6, T), late = smoothstep(63., 65.5, T);
            float fray = .52 * k.b + .30 * all_r + .34 * vn3(td * vec3(11., 11. + 9. * late, 11.) + 4.) + mix(.22, .13, late) * vn3(td * vec3(37., 37. + 25. * late, 37.) + 8.) + late * .42 * (vn3(td * vec3(4., 6., 4.) + 1.) - .38);
            cover = max(cover, sunny * mix(mix(.86, .97, early), .74, late) * smoothstep(mix(mix(.20, .02, early), -1.1, late), mix(mix(.75, .55, early), .3, late), s) * smoothstep(mix(.44, .32, max(early, late)), mix(.98, .80, early), fray + .12 * smoothstep(.4, 1., s)));
            float inside_ = smoothstep(45.5, 49., T) * smoothstep(80., 76., T) * (1. - more.z);
            f3 = clamp(.90 + .60 * rise * slant - .50 * shade * slant, .40, 1.3) * mix(.72, 1.22, k.b);
            vec3 sea3 = (vec3(.009, .023, .060) + g * vec3(.02, .04, .06)) * (.7 + 1.5 * up) * (1. - .55 * smoothstep(.05, .7, shadow));
            float wind = smoothstep(45., 52., T) * smoothstep(83., 77., T);
            vec3 cl3 = mix(vec3(.27, .45, .74), vec3(1.62, 1.72, 1.74), pow(up, 1.25)) * mix(vec3(.34, .46, .62), vec3(1.08), smoothstep(.15, 1.0, f3 * (.25 + .80 * cover)));
            c3 = mix(sea3, cl3, cover); float veil = hz * (1. - .5 * cover); c3 = c3 * (1. - .45 * veil) + vec3(.50, .84, 1.46) * veil;
            float path3 = 1. - exp(-mix(.045, .085, inside_) / (mu + .05)); c3 = mix(c3, mix(vec3(.30, .52, 1.10), vec3(.52, .68, 1.18), inside_) * mix(.10 + 1.30 * up, .55 + .75 * up, inside_), path3 * .85);
            // where it is brightest it goes from pale blue through milk white to peach, as the screen gave it
            hot3 = smoothstep(mix(.48, .20, warm), mix(1.15, .82, warm), s + .16 * inside_ * smoothstep(66., 60., T) + .22 * (vn3(td * 6. + 2.) - .5) + .10 * (k.b - .5) + .10 * sunny + .30 * wind * smoothstep(.62, .12, mu) * smoothstep(.0, .5, s) * smoothstep(66., 60., T)) * smoothstep(mix(.22, -.25, inside_), mix(.98, 1.05, inside_), cover + .06 * (k.b - .5));
            hot3 *= 1.-.33*wind*smoothstep(65.,74.,T);
            c3 = mix(c3, vec3(1.66, 1.76, 1.64) * (.80 + .22 * f3), mix(.92, .74, inside_) * smoothstep(.0, mix(.55, .90, inside_), hot3)); c3 = mix(c3, vec3(1.86, 1.22, .95) * (.94 + .12 * f3), .92 * smoothstep(mix(.40, .40, inside_), mix(.95, .94, inside_), hot3));
            c3 *= 1. - .24 * smoothstep(49., 51.8, T) * smoothstep(61., 57., T) * (1. - .75 * sat(hot3));
            float sea = smoothstep(.63,.12,cover);
            { float open2 = smoothstep(56., 63., T), rim2 = pow(1. - mu, 2.2) * smoothstep(-.3, .7, s); // later on it lies in much more light, with a broad soft rim on the sun's side
              c3 *= 1. - wind * mix(.75, .18, open2 * smoothstep(80., 76., T) + .5 * open2 * smoothstep(76., 80., T)) * (.24 + .24 * sea + .16 * (1. - up));
              c3 = mix(c3, vec3(.92, 1.22, 1.72), wind * open2 * .75 * smoothstep(.12, .62, rim2 + .30 * smoothstep(.3, .95, s)) * smoothstep(63., 72., T));
              c3 = mix(c3, vec3(1.88, 1.30, 1.06), .85 * smoothstep(63., 68., T) * smoothstep(83., 80., T) * smoothstep(.50, .85, s + .55 * (all_r - .5) + .25 * (k.b - .5)) * smoothstep(.85, .30, mu)); } // (peach where the cloud stands towards the sun, low on the right)
            c3 *= mix(vec3(1.),vec3(.79,.95,1.10),wind*(1.-smoothstep(.32,.83,hot3)));
            c3 += vec3(.53,.70,.98)*wind*exp(-mu*5.);
            c3 *= mix(vec3(1.),vec3(.96,.95,1.10),wind*smoothstep(64.,71.,T));
            // after the first drop the sun stands straight over the lower right: a wide glare in which the cloud drowns, milk white and then peach
            { float shine_ = smoothstep(83., 88., T) * smoothstep(97.5, 93.5, T), g3 = s + .34 * (all_r - .5) + .20 * (k.b - .5) + .16 * (fbm3(td * vec3(9., 15., 9.) + 3., N(4)) - .47); if (shine_ > 0.) {
                c3 = mix(c3, vec3(1.25, 1.62, 1.90) * (.86 + .22 * f3), shine_ * .85 * smoothstep(.10, .85, g3)); c3 = mix(c3, vec3(2.05, 1.23, .91) * (.86 + .20 * f3), shine_ * .95 * smoothstep(.50, .92, g3)); } }
            float burst = smoothstep(38.86, 38.94, T) * smoothstep(45.6, 43.2, T); // the same turning cloud goes on into the first drop, with the sea between it dark violet blue
            float open_ = max(max(more.z, burst), dawn_);
            if (open_ > 0.) { // before the drop the milk white and the peach run all along its edge, and at first it is too bright to see anything on it
                vec3 wq = td + .10 * (vec3(fbm3(td * 6., N(3)), fbm3(td * 6. + 7., N(3)), fbm3(td * 6. + 19., N(3))) - .45);
                float cap = fbm3(wq * 3.4 + 3., N(5)) - .47, swirl = fbm3(wq * vec3(9., 15., 9.) + 5., N(5)), wisps = fbm3(wq * vec3(26., 44., 26.) + 1., N(4));
                float r8 = 0., day8 = open_ * (1. - burst); // From the planet's rising to the drop: a clear blue in the middle, long folded banks of white cloud over it, their folds lit from above.
                if (day8 > 0.) { vec3 lz = vec3(1., 2.1, 1.); r8 = ripple(wq * lz, foot); float r9 = ripple((wq + Lt * max(.006, 2. * foot)) * lz, foot), w8 = fbm3(wq * vec3(1.7, 4.0, 1.7) + 8., N(5)), bank = smoothstep(.49, .72, w8 + .23 * r8), veil8 = smoothstep(.34, .72, fbm3(wq * vec3(3.2, 13., 3.2) + 2., N(4)) + .35 * r8), rel = clamp((r8 - r9) * 1.4, -.5, .5);
                    vec3 sea8 = mix(vec3(.20, .46, 1.26), vec3(.46, .78, 1.45), smoothstep(.95, .35, mu + .25 * (w8 - .47))), white8 = vec3(1.36, 1.56, 1.80) * (1. + .55 * rel); c3 = mix(c3, mix(mix(sea8, vec3(.80, 1.06, 1.58), .55 * veil8), white8, bank), .94 * day8); }
                if (day8 < open_) { c3 = mix(c3, mix(vec3(.62, .90, 1.42), mix(vec3(.085, .15, .62), vec3(.12, .22, .56), smoothstep(43., 45., T)) * (.55 + 1.2 * up), smoothstep(38.62, 38.7, T)), mix(.55, .88, burst) * (open_ - day8)); c3 = mix(c3, mix(vec3(1.45, 1.66, 1.86), vec3(.62, .80, 1.45) * (.35 + 1.15 * up), burst), (open_ - day8) * (.90 * smoothstep(.40, .66, swirl + .35 * (wisps - .47) - .07 * smoothstep(42., 45.2, T)) + .25 * smoothstep(.45, .6, wisps))); } // white cloud turning over a pale blue sea
                float low_ = smoothstep(-.35, .30, n.y + .35 * cap) * smoothstep(17., 22., T) * (1. - burst); float edge = smoothstep(.72, .24, mu + .34 * low_ + mix(.83, .50, day8) * cap - .42 * r8 + mix(.28, .10, day8) * (swirl - .47) - .10 * day8 - .18 * s - .05 * cover); edge = mix(edge, smoothstep(.02, .62, s - .20 * smoothstep(42., 45.2, T) + .75 * cap + .35 * (swirl - .47) + .22 * (wisps - .47) - .30 * mu), burst); c3 = mix(c3, vec3(1.70, 1.76, 1.62), open_ * smoothstep(.08, .67, edge)); c3 = mix(c3, vec3(2.40, 1.30, .86) * (.90 + .30 * vn3(td * 13.)), open_ * smoothstep(.45, .95, edge)); }
            c3 *= 1. - .22 * smoothstep(43.4, 44.4, T) * smoothstep(48., 46.6, T) * smoothstep(1.9, 1.2, c3.r / max(c3.b, .01) * 1.6);
            c3 = mix(c3, vec3(2.9, 3.0, 3.3), max(smoothstep(1.95, 2.9, day), (1. - max(dawn_, smoothstep(.55, .98, more.z))) * smoothstep(9., 11., T) * smoothstep(17., 16.2, T))); // (white until the warm cloud is there)
        }
        }
        if (own > 0.) {
            if (fly > 0.) {
                vec3 daySide = flown(td, n, Lt, mu, foot, T); daySide = mix(daySide, daySide * 1.14 + vec3(.14, .15, .16), smoothstep(38.98, 38.60, T));
                c3 = mix(c3, daySide, fly);
                // Light the foreground haze from the visible cloud tops.
                f3 = mix(f3, .72 + .50 * k.b, fly);
                hot3 = mix(hot3, smoothstep(.45,1.65,daySide.r), fly);
            }
            // seen from close by at the end, nothing but lit haze with a few soft streaks in it; clear towards the edge
            c3 = mix(c3, vec3(.36, .60, 1.40) * (.12 + .86 * smoothstep(.12, .42, s)) * (.80 + .28 * hazy) + vec3(.35, .22, .05) * smoothstep(.55, .9, hot3 + .2 * hazy), hush_ * .30 * smoothstep(.20, .50, mu));
            float passing = smoothstep(40.,42.,T)*smoothstep(52.,49.,T);
            c3 *= 1.-.39*passing*smoothstep(43.8,42.4,T)*smoothstep(.22,.92,mu);
            { float soft4 = smoothstep(43., 44.6, T) * mix(.50, 1., smoothstep(48., 45.8, T)) * smoothstep(51.5, 49.6, T); // while the camera swings round, much lit air lies before it: little contrast, a violet blue
              c3 = mix(c3, vec3(.36, .47, 1.02) * (.45 + .75 * up) + .22 * c3, .34 * soft4); c3 = mix(c3, vec3(1.95, 1.19, .90) * (.80 + .22 * f3), .75 * soft4 * smoothstep(.42, .92, s + .45 * (all_r - .5) + .2 * (k.b - .5))); }
            { float first_ = dawn_ * smoothstep(17.6, 16.4, T); c3 = mix(c3 * mix(1., .80, first_), vec3(2.35, 1.16, .60) * (.66 + .50 * f3), first_ * (.16 + .72 * smoothstep(.86, .40, mu))); } // the first cloud to be seen is lit warm all over
            col = mix(col, c3, own);
        }
        if (T < 0.) col = halfLit(td, n, Lt, mu, mu0, foot);
        }
        // The dark side with the sun behind the edge: the air glows along it, and the clouds nearby catch that glow.
        if (night > 0.) { float y = -x * nearT, foc = smoothstep(.15, 1., toSun); float far_ = -x; float reach = exp(-far_ / (.055 + .13 * foc)) * foc * foc, reach2 = exp(-far_ / (.085 + .24 * foc)) * foc * foc * smoothstep(126., 122., T);
            // The ground moves independently of the passing light. Resolve the banks
            // in the turning planet's frame, including on the unlit side of the limb.
            if (entry > 0.) {
                vec3 q = q8_(td);
                float mass = fbm3(q * vec3(12.,24.,12.), N(4));
                float scud = fbm3(q * vec3(58.,112.,58.) + 9., N(4));
                float fleck = fbm3(q * vec3(245.,420.,245.) + 4., N(3));
                float clouds = smoothstep(.40,.71,.57 * mass + .43 * scud + .16 * (all_r - .34) + .25 * (fleck - .42));
                float relief = .36 + 1.25 * smoothstep(.32,.71,fleck + .24 * (scud - .45));
                float scatter = (.32 + .68 * foc) * exp(-far_ / .36) * (1. - .69 * smoothstep(141.5,144.5,T));
                col += night * entry * vec3(.002,.21,1.03) * scatter * (.014 + clouds * clouds * relief * .40
                    + (1. - smoothstep(138.,139.,T)) * (.003 + .24 * clouds * clouds * (.38 + fleck)));
            }
            float nc = 0.; if (reach > .003 && entry < 1.) { // torn into fine threads, one field of them near the brightest part of the edge
                float here = smoothstep(.36, .74, vn3(td * 4.2 + vec3(3., 7., 1.)) * .65 + .35 * vn3(td * 11.)); vec3 w = vec3(fbm3(td * 11., N(3)), fbm3(td * 11. + 7., N(3)), fbm3(td * 11. + 19., N(3))) - .45, q = td + .042 * w;
                float big_ = fbm3(q * 10., N(3)), fine = fbm3(q * vec3(62., 88., 62.) + 9., N(5)), rip = vn3(q * vec3(210., 330., 210.)), lace = pow(sat(1. - abs(fbm3(q * vec3(38., 50., 38.) + 31. + 1.2 * w * 6., N(4)) - .47) * 6.), 2.) + .8 * pow(sat(1. - abs(fbm3(q * vec3(105., 130., 105.) + 11., N(3)) - .47) * 5.), 2.); // banks, crumbs in them, ripples, a lace of thin edges
                nc = (smoothstep(.003, .03, reach) * smoothstep(.29, .66, big_ + 1.25 * (fine - .47) + .34 * (all_r - .35)) * (.14 + 1.65 * pow(sat(fine - .20), 1.45) + .22 * lace + .55 * k.r * k.b) * (.40 + 1.2 * rip) + smoothstep(.003, .03, reach2) * .62 * all_r * all_r * (.35 + .9 * k.b) * smoothstep(125., 122., T)) * (.52 + .60 * here) * (1. - .85 * warm);
                { float mid2 = smoothstep(126., 124., T); vec2 e = (ray.xy / ray.z * .55 + mix(vec2(-.03, -.14), vec2(.045, -.095), mid2)) / mix(vec2(.23), vec2(.155, .13), mid2); nc *= mix(.06, .035, mid2) + mix(1.9, 3.0, mid2) * exp(-pow(dot(e, e), .85)); } // the glow falls on them only near the brightest part of the edge
                { vec2 e = (ray.xy / ray.z * .55 - vec2(.17, -.0)) / vec2(.17, .10); nc += smoothstep(152.4, 154., T) * exp(-dot(e, e)) * smoothstep(.34, .72, big_ + 1.4 * (fine - .47)) * (.10 + 1.5 * lace + .8 * pow(sat(fine - .2), 1.5)) * (.4 + 1.2 * rip) * .9; } } // near the end one patch of torn cloud right of the middle
            if (entry < 1.) { float tear8 = fbm3(q8_(td) * vec3(190., 290., 190.) + 4., N(5)), thread8 = pow(sat(1. - abs(fbm3(q8_(td) * vec3(70., 26., 70.) + 21., N(4)) - .47) * 7.), 2.); nc *= mix(1., .06 + 2.1 * pow(smoothstep(.30, .72, tear8), 1.5) + 1.15 * thread8, max(smoothstep(125.5, 124., T), .9 * smoothstep(150.5, 152., T))) * (1. - entry); } // (torn into crumbs and threads down to the finest)
            nc *= mix(1., mix(.62, .26, smoothstep(116.5, 119., T)), smoothstep(125., 123.8, T) * smoothstep(112.6, 114., T)); // (after the first of the accents they lie deep in the dark)
            nc *= 1. - .46 * smoothstep(110.6,113.,T) * (1. - smoothstep(122.,124.1,T))
                  * smoothstep(.045,.24,far_);
            nc *= 1.7 + (.9 * smoothstep(110.6, 112.2, T) - 1.35 * smoothstep(118.4, 120.2, T)) * smoothstep(125., 124., T); // a bright patch of them passes under the accents, and is gone before the curtains come
            // At the very end the camera is low over it: a stipple of the finest crumbs, right of the middle, that dies away; and the horizon's middle turns white.
            float last_ = smoothstep(150., 152.5, T); if (last_ > 0.) { vec2 at2 = ray.xy / ray.z * .55, e = (at2 - mix(vec2(.115, .070), vec2(.195, .095), smoothstep(156.2, 158.6, T))) / mix(vec2(.235, .115), vec2(.115, .058), smoothstep(156.2, 158.6, T)); vec3 q = td + .010 * (vec3(vn3(td * 60.), vn3(td * 60. + 9.), vn3(td * 60. + 17.)) - .5);
                nc *= mix(1., .10 * smoothstep(156., 153., T), last_); float here_ = max(exp(-pow(dot(e, e), .9)) - .01, 0.); if (here_ > 0.) { float field = 1.25 * smoothstep(.40, .70, (.55 * fbm3(q * vec3(13., 20., 13.) + 5., N(4)) + .45 * fbm3(q * vec3(44., 64., 44.) + 5., N(5)))), crumb = smoothstep(.30, .84, fbm3(q * vec3(780., 1050., 780.) + 3., N(6)) + .20 * (fbm3(q * vec3(130., 175., 130.) + 9., N(4)) - .45));
                col += night * last_ * here_ * mix(1.35, 1.1, smoothstep(155.8, 158.5, T)) * (mix(.10, .03, smoothstep(156., 158., T)) + field) * (mix(.22, .05, smoothstep(156., 158., T)) + crumb) * smoothstep(152.2, 153.6, T) * vec3(.002, .20, 1.05) * .85; }
                // And last a great cloud, lit azure, comes up from behind the horizon's bright middle and streams over to the right, wider and wider, until it is gone.
                float swell = smoothstep(159.4, 162.4, T) * smoothstep(171.5, 166.5, T); if (swell > 0.) { float open9 = smoothstep(160., 164.2, T); vec2 e9 = (at2 - mix(vec2(.165, .105), vec2(.185, .055), open9)) / mix(vec2(.105, .042), vec2(.225, .135), open9); float in9 = exp(-pow(dot(e9, e9), 1.15)); if (in9 > .004) {
                    vec3 q9 = td + .030 * (vec3(fbm3(td * 9., N(3)), fbm3(td * 9. + 7., N(3)), fbm3(td * 9. + 19., N(3))) - .45); float f1 = fbm3(q9 * vec3(9., 15., 9.) + 2., N(5)), f2 = fbm3(q9 * vec3(44., 74., 44.) + 5., N(5)), f3 = fbm3(q9 * vec3(230., 360., 230.) + 3., N(5));
                    float dens9 = smoothstep(.40, .66, .48 * f1 + .34 * f2 + .18 * f3 + .20 * (in9 - .55)); col += night * swell * in9 * dens9 * (.45 + 1.3 * f3 * f2 + .7 * smoothstep(.42, .72, f3)) * mix(vec3(.001, .150, .95), vec3(.004, .33, 1.30), smoothstep(.45, 1., dens9 * in9)) * .64; } }
                float g_ = smoothstep(152.8, 156.5, T) * mix(1., .72, smoothstep(160.5, 163.4, T)), y_ = -x; col += g_ * (vec3(.55, .74, 1.20) * exp(-y_ / .020) + vec3(.16, .26, .52) * exp(-y_ / .055)) * exp(-pow(at2.x / .24, 2.)) * (.75 + .5 * vn3(vec3(at2 * vec2(9., 30.), T * .2))); }
            col += night * ((nc * mix(.45,.83,smoothstep(121.,125.,T)) + .011) * max(reach, .85 * reach2) * vec3(.002, .22, 1.35) + vec3(.0006, .005, .020) * (.2 + nc) * exp(-far_ / .30)); }
    }
    if (night > 0.) { // the lit air seen from the dark side: a band across the edge
        float foc = smoothstep(.35, 1., toSun), f2 = foc * foc, f6 = pow(foc, 13.), core = pow(smoothstep(.80, 1., toSun), 3.), all_ = smoothstep(-.55, .60, toSun), y = -x; float w = .0255 + .006 * hot + .024 * f6 * hot;
        float accent = smoothstep(108.,111.,T)*smoothstep(124.8,123.,T);
        w *= (1. + .30*accent) * (1. - .42 * entry);
        float in_ = exp(-pow(max(y, 0.) / w, 1.55)), out_ = exp(-pow(max(-y, 0.) / ((.0085 + .004 * f2 + .009*accent) * (1. - .31 * entry)), 1.35)), band = y > 0. ? in_ : out_;
        vec3 air2 = vec3(.006, .20, 1.30) * band * (.45 + .85 * all_) + mix(vec3(.10, .34, 1.2), vec3(.62, .80, 1.35), f2) * band * band * band * (.08 + .22 * f2 + .62 * f6) + vec3(.44, .58, 1.12) * f6 * hot * exp(-pow(max(y, 0.) / (.020 + .058 * f6), 1.4)) * step(0., y) * (.62 + .8 * fbm3(rot * side * 26. + vec3(0., 0., x * 40.), N(4)))
            + vec3(1.9, 1.05, .55) * core * hot * exp(-pow(abs(y - .002) / .0065, 1.4));
        air2 += vec3(.002, .030, .22) * exp(-abs(x) / .050) * (.25 + .6 * all_); air2 *= 1.-.25*accent;
        // The luminous horizon softens during the curtains and their afterglow.
        float nightSky = smoothstep(123.,126.,T);
        air2 *= 1.-nightSky*(.46+.22*smoothstep(152.,156.,T));
        air2 += nightSky*vec3(.017,.065,.17)*exp(-abs(x)/.052)*all_*(x > 0. ? mix(.55, 1., exp(-x/.004)) : 1.);
        if (entry > 0.) {
            float vapor = fbm3(rot * side * 58. + vec3(0., 0., x * 125.), N(3));
            air2 *= 1. + entry * (1.12 * (vapor - .43) + .24 * band * band);
        }
        halo += air2 * night; if (inside > 0.) col += air2 * night; }
    return vec4(mix(halo, col, inside), inside);
}

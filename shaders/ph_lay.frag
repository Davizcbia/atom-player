#version 440
// The second easter egg: lays a smaller picture (the sculpture of cloud) over the large one. What passes close by is out of focus.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
layout(binding = 2) uniform sampler2D t;
layout(std140, binding = 3) uniform C { vec4 at, how, lo, hi, look, cool, warm, rim, warm2; } s; // as ph_cloud.frag; warm2.w: how far out of focus, a share of the picture's width
void main()
{
    o = texture(t, uv); float R = s.warm2.w; if (R < 0.) {
        if (s.warm2.z > 9.5) { // a real cloud has its own depth and glow: a little light round about it, and out of focus only when it is right before us
            vec2 unit = vec2(1., float(textureSize(t, 0).x) / float(textureSize(t, 0).y)); float width = min(-R, .88), blur = .10 + .75 * smoothstep(1.9, 3.4, -R); vec4 halo = vec4(0.), close = o * 2.; float turn = .42 * fract(dot(floor(gl_FragCoord.xy), vec2(.75487767, .56984029)));
            float size = float(textureSize(t, 0).x) * width, l1 = max(0., log2(size * .0095)), l2 = max(0., log2(size * .0015)); // how small a copy of the picture is as coarse as the places are apart
            for (int i = 0; i < 12; i++) { float a = float(i) * 2.3999632 + turn; vec2 d = unit * vec2(cos(a), sin(a)) * sqrt((float(i) + .5) / 12.); vec4 far = textureLod(t, uv + d * width * .033, l1); far.rgb = min(far.rgb, vec3(.06 + 1.7 * far.a)); /* not the small bright stars */ halo += far * (1. - float(i) / 13.5); if (blur > .12) close += textureLod(t, uv + d * width * .0052, l2); }
            if (blur > .12) o = mix(o, close / 14., blur); o.rgb += halo.rgb / 7.1111 * vec3(.30, .30, .38) * (1. - .75 * o.a); return;
        }
        // Two scattering lengths. Keep the eye sockets dark and let the
        // illuminated edge bleed into space, even where coverage is zero.
        vec2 unit=vec2(1.,float(textureSize(t,0).x)/float(textureSize(t,0).y));
        float width=min(-R,.88);
        if(s.warm2.z==5.0) width*=1.+2.1*smoothstep(1.3,2.0,-R)*(1.-smoothstep(.26,.60,uv.x));
        vec4 nearGas=o*2., halo=vec4(0.);
        for(int i=0;i<24;i++){
            float a=float(i)*2.3999632+0.42*fract(dot(floor(gl_FragCoord.xy),vec2(.75487767,.56984029)));
            vec2 d=unit*vec2(cos(a),sin(a))*sqrt((float(i)+.5)/24.);
            nearGas+=texture(t,uv+d*width*.0052);
            halo+=texture(t,uv+d*width*.033)*(1.-float(i)/27.);
        }
        nearGas/=26.; halo/=13.77778;
        vec3 bloom=halo.rgb*vec3(.56,.44,.68)+vec3(.12,.035,.17)*halo.r;
        float portrait = s.warm2.z==5. ? 1.-smoothstep(.06,.17,abs(uv.x-.5)) : 0.;
        o=mix(o,nearGas,.51-.24*portrait);
        bloom*=1.-.40*portrait;
        o.rgb+=bloom*(1.-.84*o.a);
        return;
    }
    if (R < .0006) return;
    float ratio = float(textureSize(t, 0).x) / float(textureSize(t, 0).y), turn = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) * 6.2832, sum = 1.;
    for (int i = 0; i < 28; i++) { float a = float(i) * 2.39996 + turn, r = sqrt((float(i) + .5) / 28.); vec2 d = vec2(cos(a), sin(a) * ratio) * r * R; vec4 c = texture(t, uv + d); float w = 1. + .6 * max(c.r, max(c.g, c.b)); o += c * w; sum += w; }
    o /= sum;
}

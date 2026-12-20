#version 440
layout(location = 0) in vec2 uv;
layout(location = 1) in vec2 on;
layout(location = 2) flat in vec4 how;
layout(location = 3) flat in vec4 more;
layout(location = 4) flat in vec4 part; // half of what it shows, half its size
layout(location = 5) flat in vec4 ends;
layout(location = 0) out vec4 o;
layout(binding = 1) uniform sampler2D cover;
layout(binding = 2) uniform sampler2D signs; // how much of two colours, see Signs.h
layout(std140, binding = 0) uniform U {
    mat4 camera;
    vec4 eye;  // w: time
    vec4 pal0; // w: how much of all this is there
    vec4 pal1; // w: exposure of the cover
    vec4 pal2; // w: how tall the mark is against its width, 0: none
    vec4 room; // light from below, a shaft in the middle, a flash, width / height
} u;
float gray(vec3 c) { return dot(c, vec3(0.21, 0.72, 0.07)); }
void main()
{
    vec3 lead = more.y < 3.5 ? u.pal0.rgb : u.pal1.rgb, c;
    lead *= min(1.0, 0.42 / max(gray(lead), 0.01)); // no large white areas
    if (how.w < 5.5) { // the cover
        vec2 dx = dFdx(uv), dy = dFdy(uv);
        c = textureGrad(cover, uv, dx, dy).rgb * u.pal1.w;
        if (how.w > 1.5 && how.w < 2.5) { // in two colours
            float l = gray(c);
            c = mix(lead * l * 2.6, vec3(0.8), smoothstep(0.25, 0.9, l) * 0.6);
        } else if (how.w > 3.5 && how.w < 4.5) { // as dots of different sizes
            float one = clamp(max(part.z, part.w) / 22.0, 0.018, 0.05); // half the distance between two
            vec2 at = on * part.zw / (2.0 * one), middle = floor(at) + 0.5;
            vec2 there = uv + (middle - at) * 2.0 * one / part.zw * part.xy * vec2(1.0, -1.0);
            vec3 k = textureLod(cover, there, log2(max(1.0, 2.0 * one / part.z * part.x * 1024.0))).rgb * u.pal1.w;
            float l = sqrt(clamp(gray(k) * 2.6, 0.0, 1.0)), d = length(at - middle), soft = fwidth(at.x) + 1e-4;
            c = mix(lead, vec3(0.75), 0.35 * l) * 0.75 * (1.0 - smoothstep(0.52 * l - soft, 0.52 * l + soft, d)) * smoothstep(0.05, 0.15, l) + lead * 0.02;
        } else if (how.w > 4.5) { // only its lines, as light
            vec2 e = max(vec2(1.6 / 1024.0), 0.004 * part.xy);
            float lod = log2(max(1.0, e.x * 1024.0));
            float l0 = gray(textureLod(cover, uv - vec2(e.x, 0.0), lod).rgb), l1 = gray(textureLod(cover, uv + vec2(e.x, 0.0), lod).rgb);
            float l2 = gray(textureLod(cover, uv - vec2(0.0, e.y), lod).rgb), l3 = gray(textureLod(cover, uv + vec2(0.0, e.y), lod).rgb);
            float s = length(vec2(sqrt(l1) - sqrt(l0), sqrt(l3) - sqrt(l2)));
            c = mix(lead, vec3(0.85), smoothstep(0.3, 0.8, s)) * smoothstep(0.06, 0.40, s) * 0.8 + lead * 0.015;
        }
    } else { // a sign
        vec2 at = uv, dx = dFdx(uv), dy = dFdy(uv), k = vec2(0.0);
        bool inside = true;
        if (how.w > 6.5) at.x = ends.x + mod(uv.x + more.w - ends.x, ends.z - ends.x); // a line that runs without end
        else inside = all(greaterThan(at, ends.xy)) && all(lessThan(at, ends.zw));
        if (inside) k = textureGrad(signs, at, dx, dy).rg;
        float style = mod(more.y, 4.0);
        vec3 ground, first, second;
        if (style < 0.5) { ground = lead * 0.035; first = vec3(0.60); second = lead * 0.8; }                // light on dark
        else if (style < 1.5) { ground = lead * 0.62; first = lead * 0.015; second = lead * 0.20; }         // dark on a colour
        else if (style < 2.5) { ground = vec3(0.004); first = mix(lead, vec3(0.8), 0.12) * 1.05; second = vec3(0.40); } // a colour on black
        else { ground = textureLod(cover, on * vec2(0.22, -0.22) + vec2(0.5), 6.5).rgb * u.pal1.w * 0.30; first = vec3(0.62); second = mix(lead, vec3(0.6), 0.4) * 0.6; } // on the cover, out of focus
        c = mix(mix(ground, second, k.g), first, k.r);
    }
    c *= how.z;
    c = mix(c, vec3(0.5), more.x); // it flares up
    vec2 rim = smoothstep(vec2(1.0), 1.0 - 0.02 / part.zw, abs(on));
    c *= 0.35 + 0.65 * rim.x * rim.y;
    c += u.pal0.rgb * 0.006 * u.room.x + vec3(0.12) * u.room.z; // the air in front of it
    o = vec4(c * u.pal0.w, 1.0);
}

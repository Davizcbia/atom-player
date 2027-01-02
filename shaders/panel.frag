#version 440
// The side bar. No box: the dark comes in from the left, and in it every scene is a beam of light, a strip of its own picture in the colours
// of the cover, as long as the music has it. The beam under the mouse throws its picture like a projector; the scene that is on is seen live.
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 o;
layout(binding = 1) uniform sampler2D now;      // the picture itself, half as large
layout(binding = 2) uniform sampler2D words;    // what is written, colours times their own alpha: the page; the scenes' names; what stands on the thrown picture
layout(binding = 3) uniform sampler2D pictures; // the scenes' pictures, side by side
layout(binding = 4) uniform sampler2D strips;   // for the beams: each scene's strip, 24 moments of four beats one under the other
layout(binding = 5) uniform sampler2D filmA;    // the same four beats whole, 4 across and 6 down: of the one that is thrown
layout(binding = 6) uniform sampler2D filmB;    // and of the one before it
layout(std140, binding = 0) uniform U { // lengths in points of the window
    vec4 screen; // width, height in pixels; light itself instead of numbers for an ordinary screen?; the number for white
    vec4 how;    // how far it is open, how much of the button is there, pixels in a point, seconds
    vec4 button; // its middle; is the mouse on it; is there a new version
    vec4 rows;   // where the first beam begins, from one to the next, between two groups, how thick
    vec4 groups; // the first beams of the second, third and fourth group; how much of the scenes' page is there (1) and not another (0)
    vec4 card;   // the thrown picture
    vec4 shown;  // which one, which one before it, how far from that to this, how much of it is there
    vec4 live;   // the scene that is on; can its picture be had; the drum; the height of the beam that throws
    vec4 first;  // the cover's colours; the bass
    vec4 second; // ; the high sounds
    vec4 page;   // the words' picture: width, height; where the names begin in it, how wide they are
    vec4 sheet;  // the pictures: so many across and down; the words on the thrown picture: width, height
    vec4 accent; // ; how many beams
    vec4 move;   // which of the 24 moments; can filmA, filmB be had; seconds since a picture was sent over the window
    vec4 from;   // where it came from
    vec4 from_;  // which one it is; seconds since a drop
    vec4 tilt;   // how the thrown picture hangs: turned about the upright, about the level
    vec4 turn;   // seconds since it was opened, since it was closed; can the picture be cut up
    vec4 beam[41]; // each: how long, how bright, where its strip is cut, where its name stands
} u;

vec3 film(vec3 x) { return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }
vec3 shownAs(vec3 c) { return u.screen.z > 0.5 ? pow(max(c, 0.0), vec3(2.2)) * u.screen.w : c; }
float hash(vec2 p) { uvec2 q = uvec2(ivec2(floor(p))) * uvec2(1597334677u, 3812015801u); uint n = (q.x ^ q.y) * 1597334677u; n ^= n >> 15; n *= 2246822519u; return float(n >> 8) / 16777216.0; } // whole numbers
// A scene's picture in the cover's colours: what was white stays white.
vec3 worn(vec3 c)
{
    float hi = max(c.r, max(c.g, c.b)), lo = min(c.r, min(c.g, c.b)), full = hi > 0.001 ? (hi - lo) / hi : 0.0;
    vec3 to = mix(u.second.rgb, u.first.rgb, smoothstep(0.15, 0.75, hi));
    return hi * mix(vec3(1.0), to, min(1.0, full * 1.25));
}
vec3 still(float k, vec2 at)
{
    vec2 cell = vec2(mod(k, u.sheet.x), floor(k / u.sheet.x));
    at = clamp(at, vec2(0.004), vec2(0.996));
    return worn(textureLod(pictures, (cell + at) / u.sheet.xy, 0.0).rgb);
}
vec3 moment(sampler2D film_, vec2 at)
{
    at = clamp(at, vec2(0.004), vec2(0.996));
    float f = floor(u.move.x), g = mod(f + 1.0, 24.0);
    f = mod(f, 24.0);
    vec3 a = textureLod(film_, (vec2(mod(f, 4.0), floor(f / 4.0)) + at) / vec2(4.0, 6.0), 0.0).rgb, b = textureLod(film_, (vec2(mod(g, 4.0), floor(g / 4.0)) + at) / vec2(4.0, 6.0), 0.0).rgb;
    return worn(mix(a, b, fract(u.move.x)));
}
vec3 strip_of(float k, vec2 at)
{
    vec2 cell = vec2(mod(k, 8.0), floor(k / 8.0));
    at = clamp(at, vec2(0.004, 0.06), vec2(0.996, 0.94));
    float f = floor(u.move.x), g = mod(f + 1.0, 24.0);
    f = mod(f, 24.0);
    vec3 a = textureLod(strips, (cell + vec2(at.x, (f + at.y) / 24.0)) / vec2(8.0, 6.0), 0.0).rgb, b = textureLod(strips, (cell + vec2(at.x, (g + at.y) / 24.0)) / vec2(8.0, 6.0), 0.0).rgb;
    return worn(mix(a, b, fract(u.move.x)));
}
vec3 seen_now(vec2 at)
{
    vec3 c = textureLod(now, at, 0.0).rgb;
    if (u.live.y > 1.5) { c = max(c, 0.0); c = mix(c, 0.62 + 0.38 * (1.0 - exp(-(c - 0.62) / 0.5)), step(0.62, c)); return pow(c, vec3(1.0 / 2.3)); } // one of the places after the Sphere
    return pow(film(c), vec3(1.0 / 2.2));
}
vec3 picture(float k, vec2 at) // at: 0..1 in a picture 16 to 10
{
    if (abs(k - u.live.x) < 0.5 && u.live.y > 0.5) {
        float wide = u.screen.x / u.screen.y, k2 = 1.604 / wide;
        vec2 to = k2 < 1.0 ? vec2(0.5 + (at.x - 0.5) * k2, at.y) : vec2(at.x, 0.5 + (at.y - 0.5) / k2);
        return seen_now(to);
    }
    if (abs(k - u.shown.x) < 0.5 && u.move.y > 0.5) return moment(filmA, at);
    if (abs(k - u.shown.y) < 0.5 && u.move.z > 0.5) return moment(filmB, at);
    return still(k, at);
}
float ease(float x) { x = clamp(x, 0.0, 1.0); return x * x * x * (x * (x * 6.0 - 15.0) + 10.0); }
float line(float d, float w, float one) { return clamp((w * 0.5 - abs(d)) * one + 0.5, 0.0, 1.0); }

void main()
{
    float one = u.how.z, open = u.how.x;
    vec2 p = gl_FragCoord.xy / one, all = u.screen.xy / one;
    vec3 light = vec3(0.0); // added
    vec4 sum = vec4(0.0);   // laid over: colours times their own alpha
    if (u.move.w < 1.3) {
        float t = u.move.w, grow = 1.0 - pow(1.0 - clamp(t / 0.38, 0.0, 1.0), 3.0);
        vec2 a = mix(u.from.xy, vec2(-0.02) * all, grow), size = mix(u.from.zw, 1.04 * all, grow), at = (p - a) / size;
        if (at.x > 0.0 && at.x < 1.0 && at.y > 0.0 && at.y < 1.0) {
            float wide = all.x / all.y / 1.6;
            vec2 to = mix(at, wide > 1.0 ? vec2(at.x, 0.5 + (at.y - 0.5) / wide) : vec2(0.5 + (at.x - 0.5) * wide, at.y), grow);
            // It is made of grains again on its way, larger the further it has come, and they go out one by one from the middle.
            float cell_ = mix(1.5, 3.4, grow);
            vec2 out_ = (p - 0.5 * all) * 0.30 * pow(max(0.0, t - 0.40), 1.5), q_ = p - out_; // they drift apart
            vec2 g = floor(q_ / cell_);
            float h = hash(g), h2 = hash(g + 71.0);
            vec2 mid = (g + 0.5 + 0.42 * grow * (vec2(h2, fract(h2 * 57.0)) - 0.5)) * cell_;
            float dot_ = smoothstep(0.30 + 0.34 * fract(h * 13.0), 0.10, length(q_ - mid) / cell_) * (0.75 + 0.5 * fract(h * 29.0));
            float gone = smoothstep(0.0, 0.34, t - 0.36 - 0.42 * h - 0.14 * length((at - 0.5) * vec2(1.6, 1.0)));
            vec3 pic = (u.move.y > 0.5 ? moment(filmA, to) : still(u.from_.x, to));
            pic = mix(pic, pic * (0.25 + 2.5 * dot_) + u.accent.rgb * 0.16 * dot_, smoothstep(0.10, 0.42, t)) * (1.0 + 0.9 * exp(-t * 9.0));
            float there = (1.0 - gone) * mix(1.0, min(1.0, dot_), smoothstep(0.16, 0.50, t) * 0.95);
            float behind = 1.0 - smoothstep(0.50, 1.15, t); // black behind the grains until what was there before has gone
            sum = vec4(shownAs(pic) * there, 1.0 - (1.0 - there) * (1.0 - behind));
        }
    }
    bool cut = u.turn.z > 0.5 && u.turn.x < 1.0 && u.groups.w > 0.5, let = u.turn.z > 0.5 && u.turn.y < 0.7;
    float hand = cut ? smoothstep(0.50, 0.64, u.turn.x) : let ? 0.0 : 1.0; // from the slices to the beams
    if (cut || let) {
        float t = cut ? u.turn.x : u.turn.y, reach_ = min(all.x * 1.05, 620.0), e = cut ? ease(t / 0.52) : 1.0 - ease(t / 0.44), there = cut ? 1.0 - hand : 1.0 - smoothstep(0.36, 0.66, t);
        float dim = cut ? smoothstep(0.0, 0.07, t) * (1.0 - smoothstep(0.40, 0.78, t)) : smoothstep(0.0, 0.05, t) * (1.0 - smoothstep(0.24, 0.60, t));
        dim *= 1.0 - smoothstep(0.55, 1.05, p.x / reach_); // only the left of the picture is drawn in; the rest stays as it is
        vec4 s = vec4(0.0, 0.0, 0.0, u.screen.z > 0.5 ? 1.0 - pow(1.0 - 0.90 * dim, 2.2) : 0.90 * dim);
        for (int q_ = 0; q_ < 4; ++q_) {
            float g = float(q_), from = q_ == 0 ? 0.0 : q_ == 1 ? u.groups.x : q_ == 2 ? u.groups.y : u.groups.z, to = q_ == 0 ? u.groups.x : q_ == 1 ? u.groups.y : q_ == 2 ? u.groups.z : u.accent.w;
            float band = all.y / u.accent.w, step_ = mix(band, u.rows.y, e), y = p.y - mix(0.0, u.rows.x + g * u.rows.z, e), k = floor(y / step_);
            if (k < from || k >= to) continue;
            float h = hash(vec2(k, 5.0)), dy = y - (k + 0.5) * step_, thick = mix(band, u.rows.w, e), late = 0.14 * h + 0.10 * abs(k / u.accent.w - 0.5);
            float in_e = cut ? ease((t - late) / 0.38) : 1.0 - ease((t - late * 0.7) / 0.34);
            float end = mix(reach_, max(u.beam[int(k)].x, 40.0), in_e);
            float in_ = clamp((thick * 0.5 - abs(dy)) * one + 0.5, 0.0, 1.0) * clamp((end - p.x) * one + 0.5, 0.0, 1.0), move_ = 1.3 * in_e * (1.0 - in_e), edge_ = smoothstep(0.0, 0.5, in_e);
            // A slice carries the whole width of the picture along, pressed together; the faster it goes the brighter it is.
            vec3 a = vec3(0.0);
            for (int j = 0; j < 4; ++j) a += seen_now(clamp(vec2((p.x - float(j) * 9.0 * move_) / end * reach_ / all.x, (k + 0.5 + dy / thick * 0.98) / u.accent.w), vec2(0.001), vec2(0.999)));
            a *= 0.25 * (1.0 + 1.3 * move_);
            a += (u.accent.rgb * 0.7 + 0.3) * (exp(-max(end - p.x, 0.0) / 5.0) * 1.1 * smoothstep(0.02, 0.2, move_) + 0.10 * move_);
            in_ *= mix(1.0 - smoothstep(0.55, 1.0, p.x / reach_), 1.0, edge_); // where it begins there is no cut through the picture
            s = mix(s, vec4(shownAs(a), 1.0), in_ * there);
            s.rgb += shownAs((u.accent.rgb * 0.8 + 0.2) * 0.55 * move_ * exp(-max(p.x - end, 0.0) / 46.0) * step(end, p.x) * clamp((thick * 0.5 - abs(dy)) * one + 0.5, 0.0, 1.0) * there);
        }
        sum = s + sum * (1.0 - s.a);
    }
    if (open > 0.0) {
        // Where on the thrown picture this is: it hangs turned in the air, seen from 1000 points away.
        float sy = sin(u.tilt.x), cy = cos(u.tilt.x), sp = sin(u.tilt.y), cp = cos(u.tilt.y);
        vec3 ux = vec3(cy, 0.0, -sy), uy = vec3(sy * sp, cp, cy * sp), un = cross(ux, uy);
        vec2 mid_ = u.card.xy + u.card.zw * 0.5, half_ = u.card.zw * 0.5;
        vec3 dir = vec3(p - mid_, 1000.0), hit = vec3(0.0, 0.0, -1000.0) + dir * (1000.0 * un.z / dot(dir, un));
        vec2 on_card = vec2(dot(hit, ux), dot(hit, uy)) / u.card.zw + 0.5;
        vec3 c0 = -half_.x * ux - half_.y * uy, c1 = -half_.x * ux + half_.y * uy; // its left corners, where the cone ends
        vec2 s0 = mid_ + c0.xy * 1000.0 / (1000.0 + c0.z), s1 = mid_ + c1.xy * 1000.0 / (1000.0 + c1.z);
        float edge_x = 0.5 * (s0.x + s1.x);
        // The dark: deep at the edge, gone without an edge.
        float reach = mix(560.0, 470.0, u.groups.w), seen = u.shown.w * u.groups.w;
        float dark = 0.93 * (1.0 - smoothstep(0.42, 1.0, p.x / (reach * (0.4 + 0.6 * open))));
        vec2 q = (on_card - 0.5) * u.card.zw;
        float off = length(max(abs(q) - half_, 0.0));
        dark = 1.0 - (1.0 - dark) * (1.0 - 0.78 * seen * exp(-off * off / 3600.0)); // (joined without a seam)
        dark *= cut || let ? hand : smoothstep(0.0, 0.5, open);
        vec3 c = vec3(0.012, 0.013, 0.018) + 0.018 * u.first.rgb * (1.0 - p.x / reach);

        float list = u.groups.w;
        float name = 1.0; // how much of the names is seen here
        if (list > 0.001) {
            float y = p.y - u.rows.x, g = 0.0;
            if (y >= u.groups.x * u.rows.y + u.rows.z * 0.5) g = 1.0;
            if (y >= u.groups.y * u.rows.y + u.rows.z * 1.5) g = 2.0;
            if (y >= u.groups.z * u.rows.y + u.rows.z * 2.5) g = 3.0;
            float from = g < 0.5 ? 0.0 : g < 1.5 ? u.groups.x : g < 2.5 ? u.groups.y : u.groups.z, to = (g < 0.5 ? u.groups.x : g < 1.5 ? u.groups.y : g < 2.5 ? u.groups.z : u.accent.w) - 1.0;
            float k = clamp(floor((y - g * u.rows.z) / u.rows.y), from, to);
            float dy = y - g * u.rows.z - (k + 0.5) * u.rows.y; // from the middle of the beam
            vec4 b = u.beam[int(k)];
            float come = cut || let ? 1.0 : smoothstep(0.0, 1.0, clamp(open * 1.9 - 0.9 * abs(k / u.accent.w - 0.35), 0.0, 1.0)); // one after the other when it opens
            float end = b.x * come * list, in_ = line(dy, u.rows.w, one) * clamp((end - p.x) * one + 0.5, 0.0, 1.0) * smoothstep(1.0, 9.0, end) * hand;
            come *= hand;
            name *= 1.0 - smoothstep(330.0, 440.0, b.w);
            bool on = abs(k - u.live.x) < 0.5;
            vec3 strip = on && u.live.y > 0.5 ? picture(k, vec2(0.08 + 0.84 * p.x / max(300.0, end), 0.5 + dy / 205.0)) : strip_of(k, vec2(0.08 + 0.84 * p.x / max(300.0, end), 0.5 + dy / max(u.rows.w, 1.0) * 0.9));
            float q_ = clamp(p.x / max(end, 1.0), 0.0, 1.0), head = exp(-max(end - p.x, 0.0) / 4.0), along = 0.30 + 1.25 * q_ * q_, soft = 1.0 - 0.72 * pow(min(1.0, abs(dy) / (u.rows.w * 0.5)), 2.2);
            vec3 own = on ? mix(u.accent.rgb, vec3(1.0), 0.35) : u.first.rgb * 0.75 + 0.25;
            if (on) strip = strip * 1.5 + u.accent.rgb * (0.16 + 0.22 * q_);
            vec3 lit = (strip * 1.45 * along * soft + own * (0.16 * q_ * q_ + 1.0 * head)) * b.y;
            c = mix(c, lit, in_ * smoothstep(0.0, 0.12, open));
            float full_ = mix(1.0, clamp(1.5 * max(lit.r, max(lit.g, lit.b)) - 0.1, 0.0, 1.0), smoothstep(330.0, 480.0, p.x)); // out over the picture only its light is there
            dark = max(dark, in_ * full_ * min(1.0, open * 3.0));
            // What it gives to the air around it.
            float away = max(abs(dy) - u.rows.w * 0.5, 0.0), past = max(p.x - end, 0.0);
            light += own * b.y * b.y * (0.30 * exp(-away / 2.6 - past / (on ? 30.0 : 10.0)) + 0.10 * exp(-away / 9.0 - past / 24.0)) * (1.0 - in_) * come * list * (0.15 + 0.85 * exp(-max(end - p.x, 0.0) / 34.0));

            // Sparks that a drum throws off its end.
            if (past > 0.0 && past < 120.0) {
                float lane = floor(p.y / 1.6), h = hash(vec2(lane, k));
                float gone = fract(h * 7.0 + u.how.w * (0.9 + 1.3 * h)), where = 6.0 + 100.0 * gone * (0.35 + 0.65 * fract(h * 31.0));
                float d = abs(past - where);
                light += own * step(0.45, h) * (1.0 - gone) * (1.0 - gone) * exp(-d * d / (0.5 + 5.0 * gone)) * (0.25 * b.y * b.y + 1.5 * u.live.z * smoothstep(0.25, 1.0, b.y)) * come * list * (1.0 - smoothstep(0.3, 1.0, abs(dy) / max(u.rows.w, 1.0)));
            }

            // The cone of light from the beam to its picture.
            if (seen > 0.001) {
                float tip = u.beam[int(u.shown.x)].x * come, s = (p.x - tip) / max(1.0, edge_x - tip);
                float a = u.live.w - u.rows.w * 0.5, z = u.live.w + u.rows.w * 0.5;
                if (s > 0.0 && s < 1.0) {
                    float top = mix(a, s0.y, s), low = mix(z, s1.y, s), v = (p.y - top) / max(low - top, 1.0);
                    float mask = clamp((p.y - top) * one * 0.7 + 0.5, 0.0, 1.0) * clamp((low - p.y) * one * 0.7 + 0.5, 0.0, 1.0);
                    if (mask > 0.0) {
                        vec3 ray = mix((picture(u.shown.y, vec2(0.03, v)) + picture(u.shown.y, vec2(0.16, v))) * 0.5, (picture(u.shown.x, vec2(0.03, v)) + picture(u.shown.x, vec2(0.16, v)) + picture(u.shown.x, vec2(0.34, v))) * 0.4, u.shown.z);
                        float dust = 0.80 + 0.35 * sin(v * 61.0 + u.how.w * 0.9) * sin(v * 23.0 - u.how.w * 0.6);
                        light += (ray * 0.62 + u.accent.rgb * 0.06) * mask * seen * dust * mix(1.05, 0.26, pow(s, 0.7));
                        // The grains the picture is made of fly along it, each in the colour of the place it goes to.
                        for (int q_ = 0; q_ < 3; ++q_) {
                            float lanes = q_ == 0 ? 150.0 : q_ == 1 ? 97.0 : 61.0, lane = floor(v * lanes), h = hash(vec2(lane, float(q_) + 3.0));
                            float run = s * (q_ == 0 ? 7.0 : 5.0) - u.how.w * (1.1 + 1.5 * h) * (1.0 + 0.5 * u.live.z) - h * 17.0, n = floor(run), g_ = hash(vec2(n, lane + 50.0 * float(q_)));
                            float dx = (fract(run) - 0.25 - 0.5 * g_) * (edge_x - tip) / (q_ == 0 ? 7.0 : 5.0), dv = (fract(v * lanes) - 0.5) * (low - top) / lanes;
                            float r_ = 0.55 + 0.85 * g_, grain = exp(-(dx * dx / (r_ * r_ * 2.6) + dv * dv / (r_ * r_))) * step(0.34, g_);
                            light += (picture(u.shown.x, vec2(0.04 + 0.9 * g_, (lane + 0.5) / lanes)) * 2.0 + u.accent.rgb * 0.16) * grain * seen * (0.55 + 0.6 * u.live.z);
                        }
                        name *= 1.0 - 0.25 * mask * seen;
                    }
                }
            }
            if (abs(k - u.shown.x) < 0.5) name *= 1.0 - seen; // its name stands on the picture
            // The names, each at the end of its beam.
            float x = p.x - b.w * (cut || let ? 1.0 : mix(0.75, 1.0, come)) - 2.0;
            if (x > 0.0 && x < u.page.w - 2.0 && p.x < u.card.x + mix(400.0, -2.0, seen)) {
                vec4 w = texture(words, vec2(u.page.z + 2.0 + x, p.y) / u.page.xy) * name * list * come;
                c = c * (1.0 - w.a) + w.rgb;
                dark = max(dark, w.a);
            }
        }
        // The page's own words.
        if (p.x < u.page.z) {
            vec4 w = texture(words, p / u.page.xy) * smoothstep(0.25, 1.0, open);
            c = c * (1.0 - w.a) + w.rgb;
            dark = max(dark, w.a);
        }
        // The thrown picture.
        if (seen > 0.001) {
            vec2 at = on_card;
            vec2 edge = clamp((u.card.zw * 0.5 - abs(q)) * one + 0.5, 0.0, 1.0);
            float in_ = edge.x * edge.y;
            if (in_ > 0.0) {
                float near_ = 0.965 - 0.02 * u.live.z + 0.02 * sin(u.how.w * 0.5);
                vec2 to = 0.5 + (at - 0.5) * near_;
                if (u.shown.z > 0.999) { // what is bright stands out of it: followed along the line of sight
                    vec3 v = vec3(dot(dir, ux), dot(dir, uy), dot(dir, un));
                    vec2 lean = v.xy / v.z * 62.0 / u.card.zw;
                    float was_h = 0.0, was_r = 1.0;
                    vec2 found = to;
                    for (int j = 0; j < 22; ++j) {
                        float ray_h = 1.0 - float(j) / 21.0;
                        vec2 a = to - lean * (ray_h - 0.35);
                        vec3 c_ = (picture(u.shown.x, a) + picture(u.shown.x, a + vec2(0.006, 0.004)) + picture(u.shown.x, a + vec2(-0.005, 0.007)) + picture(u.shown.x, a - vec2(0.002, 0.009))) * 0.25;
                        float h_ = pow(max(c_.r, max(c_.g, c_.b)), 0.8);
                        if (h_ >= ray_h) { float f = clamp((was_r - was_h) / max((was_r - was_h) + (h_ - ray_h), 1e-4), 0.0, 1.0); found = to - lean * (mix(was_r, ray_h, f) - 0.35); break; }
                        was_h = h_; was_r = ray_h; found = a;
                    }
                    to = found;
                }
                vec2 cell = floor(p / 2.0);
                float h = hash(cell), front = (u.shown.w < 0.999 && u.shown.z > 0.999 ? u.shown.w : u.shown.z) * 1.75 - at.x * 0.55 - 0.30 * h;
                float came = smoothstep(0.0, 0.16, front - 0.18 * h), lit_ = came * (1.0 - smoothstep(0.10, 0.55, front));
                bool first_ = u.shown.z > 0.999;
                vec2 grain = (cell + 0.5) * 2.0;
                float dot_ = smoothstep(1.25, 0.35, length(p - grain));
                vec3 new_ = picture(u.shown.x, to);
                new_ = mix(new_, new_ * (0.35 + 2.3 * dot_) + u.accent.rgb * 0.30 * dot_, lit_);
                vec3 pic = mix(first_ ? vec3(0.0) : picture(u.shown.y, to), new_, came) * (1.06 + 0.16 * u.live.z);
                if (first_) in_ *= mix(came * mix(1.0, dot_, lit_), 1.0, smoothstep(0.9, 1.0, u.shown.w));
                pic *= 1.0 - 0.78 * smoothstep(0.52, 1.0, at.y);                           // the words stand on it
                pic += (u.accent.rgb * 0.5 + 0.5) * 0.9 * exp(-at.x * u.card.z / 1.6);     // where the light falls in
                vec4 w = texture(words, (vec2(u.page.z + u.page.w, 0.0) + at * u.sheet.zw) / u.page.xy);
                pic = pic * (1.0 - w.a) + w.rgb;
                c = mix(c, pic, in_ * seen);
                dark = max(dark, in_ * seen);
            }
            { // and it lights up the air around it with what it shows there
                vec2 a = clamp(at, vec2(0.0), vec2(1.0)), b = mix(a, vec2(0.5), 0.16);
                vec3 glow = (picture(u.shown.x, b) + picture(u.shown.x, mix(a, vec2(0.5), 0.34)) + picture(u.shown.x, clamp(b + vec2(0.10, 0.13), 0.02, 0.98)) + picture(u.shown.x, clamp(b - vec2(0.12, 0.09), 0.02, 0.98))) * 0.25;
                light += (glow * 0.62 * (1.0 + 0.5 * u.live.z) + u.accent.rgb * 0.05) * seen * (0.55 * exp(-off / 22.0) + 0.45 * exp(-off / 75.0)) * (1.0 - in_) * smoothstep(edge_x - 170.0, edge_x + 30.0, p.x) * smoothstep(245.0, 120.0, off);
            }
        }
        if (u.screen.z > 0.5) dark = 1.0 - pow(1.0 - clamp(dark, 0.0, 1.0), 2.2); // laid over light itself: as dark to the eye as over numbers
        sum = vec4(shownAs(c) * dark, dark) + sum * (1.0 - dark);
        sum.rgb += shownAs(light * smoothstep(0.0, 0.6, open));
    }
    if (u.how.y > 0.0) { // the button: four short beams that move with the music
        vec2 q = p - u.button.xy;
        float shade = 0.55 * u.how.y * exp(-dot(q, q) / 1500.0);
        vec3 c = vec3(0.0);
        float a = 0.0;
        for (int k = 0; k < 4; ++k) {
            float long_ = 20.0 + 12.0 * u.button.z + 5.0 * (k == 0 ? u.second.w : k == 3 ? u.first.w : 0.5 * (u.first.w + u.second.w)) * (0.6 + 0.4 * sin(u.how.w * 3.0 + float(k) * 2.1)) + 5.0 * sin(float(k) * 1.9 + 0.6);
            float in_ = line(q.y + 10.5 - float(k) * 7.0, 3.0, one) * clamp((long_ - p.x + 14.0) * one + 0.5, 0.0, 1.0) * u.how.y;
            float head = exp(-max(long_ + 14.0 - p.x, 0.0) / 9.0);
            c = mix(c, mix(u.accent.rgb * 0.8, vec3(1.0), head), in_);
            a = max(a, in_);
        }
        if (u.button.w > 0.5) { float d = clamp((3.6 - length(q - vec2(30.0, -14.0))) * one + 0.5, 0.0, 1.0) * u.how.y; c = mix(c, vec3(0.30, 0.92, 0.50), d); a = max(a, d); } // a new version
        if (u.screen.z > 0.5) shade = 1.0 - pow(1.0 - shade, 2.2);
        vec4 b = vec4(shownAs(c) * a, a + shade * (1.0 - a));
        sum = b + sum * (1.0 - b.a);
    }
    o = sum;
}

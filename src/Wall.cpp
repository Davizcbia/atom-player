#include "Wall.h"
#include <algorithm>
#include <cmath>
#include <random>

namespace {
constexpr float kRadius = 7.0f; // of the wall; its axis is 2 in front of the place where the subject stands, see screen.vert
constexpr float kTall = 3.3f;    // above and below this nothing can be seen
// What screens show, see screen.frag.
enum Kind { Plain = 0, TwoColors = 2, Dots = 4, Lines = 5, Text = 6, Running = 7 };
float pick(int a, int b, int c = 0)
{
    quint32 h = quint32(a) * 73856093u ^ quint32(b) * 19349663u ^ quint32(c) * 83492791u;
    h = h * 747796405u + 2891336453u;
    h = ((h >> ((h >> 28) + 4)) ^ h) * 277803737u;
    return float(((h >> 22) ^ h) >> 8) / 16777216.f;
}
float towards(float from, float to, double dt, double seconds) { return from + (to - from) * float(1 - std::exp(-dt / seconds)); }
float smooth(float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3 - 2 * x); }
}

float Wall::chance()
{
    dice_ = dice_ * 747796405u + 2891336453u;
    const quint32 w = ((dice_ >> ((dice_ >> 28) + 4)) ^ dice_) * 277803737u;
    return float(((w >> 22) ^ w) >> 8) / 16777216.f;
}

void Wall::setSigns(const std::vector<Sign>& signs)
{
    signs_ = signs;
    contents_.clear();
    beside_[0] = beside_[1] = -1;
    // Families: 0 the whole cover, 1 its subject, 2 other parts of it, 3 title, 4 one word, 5 artist, 6 card, 7 mark, 8 a running line.
    contents_.push_back({-1, 0, Plain, 0, 1, 2.0f});
    contents_.push_back({-1, 0, TwoColors, 0, 1, 0.7f});
    contents_.push_back({-1, 0, Dots, 0, 1, 0.8f});
    contents_.push_back({-1, 0, Lines, 0, 1, 0.8f});
    for (int view : {1, 2}) // the subject, near and nearer
        for (int kind : {Plain, TwoColors, Dots, Lines}) contents_.push_back({-1, view, kind, 1, 0, kind == Plain ? 1.4f : 0.7f});
    for (int view : {3, 4, 5, 6, 7}) contents_.push_back({-1, view, view % 2 ? int(Plain) : int(TwoColors), 2, 0, 0.9f});
    for (size_t k = 0; k < signs.size(); ++k) {
        static const int family[] = {3, 4, 5, 6, 7, 8};
        static const float weight[] = {1.3f, 0.8f, 1.2f, 1.3f, 1.5f, 1.5f};
        contents_.push_back({int(k), 0, signs[k].what == Sign::Ticker ? int(Running) : int(Text), family[signs[k].what], signs[k].what == Sign::Ticker ? 6.f : signs[k].aspect, weight[signs[k].what]});
    }
    used_.assign(contents_.size(), 0);
    for (size_t k = 0; k < contents_.size(); ++k) { // two that stand beside the large cover
        const Content& c = contents_[k];
        if (c.sign < 0 || c.aspect < 1.2f || c.aspect > 5.5f) continue;
        if (c.family == 3 && beside_[0] < 0) beside_[0] = int(k);
        if (c.family == 7 && signs[size_t(c.sign)].way == 0) beside_[1] = int(k);
        if (c.family == 5 && beside_[1] < 0) beside_[1] = int(k);
    }
    for (Column& c : columns_) for (Item& i : c.items) i.content = -1;
    for (size_t c = 0; c < columns_.size(); ++c) for (size_t i = 0; i < columns_[c].items.size(); ++i) pickFor(c, i);
}

// The wall: columns of very different widths, in each of them screens of different heights, some rows parted again.
void Wall::build()
{
    columns_.clear();
    used_.assign(contents_.size(), 0);
    int id = 0;
    std::vector<float> wide; // from the middle to the right, then to the left
    auto column = [&](float at, float width) {
        Column c{at, width / 2, 0, 0, {}};
        float last = 0;
        auto item = [&](float x, float y, float w, float h) { c.items.push_back({x, y, w / 2, h / 2, id, -1, int(8 * chance())}); ++id; };
        while (c.tall < 9.5f) {
            float h;
            const float kind = chance();
            if (width > 1.3f && kind < 0.30f) { // a large one with two small ones at its side
                const float part = 0.58f + 0.12f * chance();
                h = width * part * (0.62f + 0.4f * chance());
                const float cut = 0.38f + 0.24f * chance(), side = chance() < 0.5f ? 1.f : -1.f;
                item(-side * width * (1 - part) / 2, c.tall + h / 2, width * part, h);
                item(side * width * part / 2, c.tall + h * cut / 2, width * (1 - part), h * cut);
                item(side * width * part / 2, c.tall + h * (1 + cut) / 2, width * (1 - part), h * (1 - cut));
            } else if (width > 1.0f && kind < 0.52f) { // two of different widths
                const float part = chance() < 0.5f ? 0.36f : 0.64f;
                h = width * (0.30f + 0.22f * chance());
                item(-width * (1 - part) / 2, c.tall + h / 2, width * part, h);
                item(width * part / 2, c.tall + h / 2, width * (1 - part), h);
            } else {
                static const float large[] = {1.f, 1.78f, 2.6f, 1.4f, 6.f, 3.4f}, small[] = {1.f, 0.5f, 1.7f, 0.72f, 0.34f, 2.4f};
                float a;
                do a = (width > 1.2f ? large : small)[int(6 * chance())]; while (std::abs(a - last) < 0.2f);
                last = a;
                h = width / a;
                item(0, c.tall + h / 2, width, h);
            }
            c.tall += h;
        }
        c.start = c.tall * chance();
        columns_.push_back(std::move(c));
    };
    const float widths[] = {2.5f, 0.75f, 1.7f, 1.05f, 2.1f, 0.6f, 1.35f};
    const float middle = 2.2f;
    column(0, middle);
    for (float side : {1.f, -1.f}) {
        float at = middle / 2;
        int was = -1, was2 = -1;
        while (at < 10.5f) {
            int k;
            do k = int(7 * chance()); while (k == was || k == was2 || (was < 0 && widths[k] > 1.6f));
            was2 = was;
            was = k;
            column(side * (at + widths[k] / 2), widths[k]);
            at += widths[k];
        }
    }
    std::sort(columns_.begin(), columns_.end(), [](const Column& a, const Column& b) { return a.at < b.at; });
    for (Column& c : columns_) for (Item& i : c.items) i.now = std::fmod(i.y + c.start, c.tall) - c.tall / 2;
    for (size_t c = 0; c < columns_.size(); ++c) for (size_t i = 0; i < columns_[c].items.size(); ++i) pickFor(c, i);
}

// What this screen shows next: something of a fitting shape that is least to be seen around it, and on the whole wall.
void Wall::pickFor(size_t column, size_t which)
{
    Item& me = columns_[column].items[which];
    const float a = me.w / me.h;
    std::vector<float> cost(contents_.size(), 0.f);
    for (size_t k = 0; k < contents_.size(); ++k) {
        const Content& c = contents_[k];
        const float off = c.aspect > 0 ? std::abs(std::log(a / c.aspect)) : c.view == 7 || (a < 4.f && a > 0.25f) ? 0.f : 1.f;
        const bool running = c.kind == Running;
        cost[k] = running ? (a > 3.f ? 0.f : 99.f) : off > (c.sign >= 0 ? 0.62f : 0.22f) ? 60 + off : off * 2.2f;
        cost[k] += 1.1f * float(used_[k]) / c.weight + 1.2f * chance();
        if (int(k) == me.content) cost[k] += 20;
        if (c.family == 2 && me.w * me.h > 0.35f) cost[k] += 9; // a piece of the cover may cut letters in half: only on small screens
    }
    for (size_t c = column > 0 ? column - 1 : 0; c <= std::min(column + 1, columns_.size() - 1); ++c)
        for (const Item& i : columns_[c].items) {
            if (i.content < 0 || &i == &me) continue;
            const float far = std::abs(i.now - me.now);
            if (far > 3.f) continue;
            const float near = 1 - far / 3.f;
            for (size_t k = 0; k < contents_.size(); ++k) {
                if (int(k) == i.content) cost[k] += 14 * near;
                else if (contents_[k].family == contents_[size_t(i.content)].family) cost[k] += 4.f * near;
            }
        }
    if (me.content >= 0) --used_[size_t(me.content)];
    me.content = int(std::min_element(cost.begin(), cost.end()) - cost.begin());
    ++used_[size_t(me.content)];
}

void Wall::begin(bool withDrop)
{
    screens.clear();
    if (contents_.empty()) setSigns(signs_);
    build(); // never twice the same wall
    split_ = slide_ = push_ = 0;
    beat_ = 0;
    sinceHit_ = 9;
    oneUp_ = 0;
    rise_ = withDrop ? 1.f : 0.f;
    flare = beam = 0;
    sinceFlare_ = withDrop ? 0 : 9;
    to(withDrop ? Full : One);
    if (!stones_.empty()) return;
    std::mt19937 rng(11);
    std::uniform_real_distribution<float> uni(0.f, 1.f);
    for (int k = 0; k < 84; ++k) {
        Stone s;
        s.at = QVector3D((uni(rng) - 0.5f) * 9, (uni(rng) - 0.5f) * 6, -3.8f + 5.8f * uni(rng));
        s.way = QVector3D((uni(rng) - 0.5f) * 0.22f, 0.04f + 0.14f * uni(rng), (uni(rng) - 0.5f) * 0.05f);
        s.axis = QVector3D(uni(rng) - 0.5f, uni(rng) - 0.5f, uni(rng) - 0.5f).normalized();
        s.turn = uni(rng) * 360;
        s.speed = 8 + 34 * uni(rng);
        const float u = uni(rng);
        s.size = k < 9 ? 0.26f + 0.20f * u : 0.035f + 0.14f * u * u; // a few large ones, many splinters
        s.shape = k % 3 == 0 ? QVector3D(0.35f, 1.5f, 0.45f) : k % 3 == 1 ? QVector3D(1.2f, 0.75f, 0.6f) : QVector3D(1, 0.9f, 0.8f);
        s.seed = uni(rng);
        s.form = k % kRockForms;
        stones_.push_back(s);
    }
}

void Wall::drop()
{
    if (part_ == One || part_ == Rise) { rise_ = 1; to(Full); }
    else if (part_ == Full) to(Split);
    sinceFlare_ = 0;
    push_ = 1;
}

void Wall::show(const Content& c, int id, float angle, float y, float halfW, float halfH, float radius, float roll, float level, float white)
{
    if (level < 0.06f || int(screens.size()) >= kMostScreens) return;
    const float seed = pick(id, 5), a = halfW / halfH;
    Screen s{angle, y, halfW, halfH, radius, roll, level, float(c.kind), 0.5f, 0.5f, 0.5f, 0.5f, white, 0, seed, 0, 0, 0, 1, 1};
    if (c.sign >= 0) { // all of it, with a little room around
        const Sign& g = signs_[size_t(c.sign)];
        s.u = (g.u0 + g.u1) / 2;
        s.v = (g.v0 + g.v1) / 2;
        float w = (g.u1 - g.u0) / 2, h = (g.v1 - g.v0) / 2;
        if (c.kind == Running) { w = h * a; s.u = g.u0 + w; s.move = float(t_) * (seed < 0.5f ? 0.22f : -0.22f) * h * 2; }
        else {
            w *= 1.10f;
            h = std::max(h + 0.05f * w, w / a);
            w = std::max(w, h * a);
        }
        s.halfU = w;
        s.halfV = h;
        s.u0 = g.u0; s.v0 = g.v0; s.u1 = g.u1; s.v1 = g.v1;
        int style = int(4 * pick(id, 6, int(s.kind) + c.sign));
        if (g.thin && style == 1) style = 2; // thin lines need a dark ground
        s.colors = float(style) + (pick(id, 7, c.sign) < 0.65f ? 0.f : 4.f);
        s.white *= 0.4f;
        screens.push_back(s);
        return;
    }
    s.colors = pick(id, 6, c.view) < 0.6f ? 0.f : 4.f;
    const float drift = float(t_) * 0.16f + 6.28f * seed;
    float half = 0.5f;
    if (c.view == 1 || c.view == 2) { half = sh_ * (c.view == 1 ? 0.90f : 0.52f); s.u = su_; s.v = c.view == 1 ? sv_ : sv_ - 0.25f * sh_; }
    else if (c.view > 2) {
        static const float where[5][3] = {{0.22f, 0.24f, 0.17f}, {0.78f, 0.28f, 0.15f}, {0.26f, 0.76f, 0.16f}, {0.75f, 0.74f, 0.18f}, {0.5f, 0.12f, 0.12f}};
        const float* p = where[c.view - 3];
        s.u = p[0]; s.v = p[1]; half = p[2];
    }
    if (c.view > 0) { // a slow camera
        half *= 1 + 0.10f * std::sin(drift);
        s.u += 0.03f * std::sin(drift * 0.7f);
        s.v += 0.02f * std::cos(drift * 0.9f);
        half *= std::pow(std::max(a, 1 / a), 0.35f);
    }
    s.halfU = a > 1 ? half : half * a; // never drawn out of shape
    s.halfV = a > 1 ? half / a : half;
    if (s.halfU > 0.5f) { s.halfV *= 0.5f / s.halfU; s.halfU = 0.5f; }
    if (s.halfV > 0.5f) { s.halfU *= 0.5f / s.halfV; s.halfV = 0.5f; }
    s.u = std::clamp(s.u, s.halfU, 1 - s.halfU);
    s.v = std::clamp(s.v, s.halfV, 1 - s.halfV);
    screens.push_back(s);
}

void Wall::step(double dt, float hit, float bass, float loud, bool cuts, float bright)
{
    cuts_ = cuts;
    t_ += dt;
    since_ += dt;
    sinceHit_ += dt;
    sinceFlare_ += dt;
    bass_ = towards(bass_, bass, dt, 0.05);
    push_ *= float(std::exp(-dt / 0.35));
    if (hit > 0.3f && sinceHit_ > 0.2 && bright > 0.3f) {
        ++beat_;
        sinceHit_ = 0;
        strong_ = hit;
        push_ = std::max(push_, 0.5f * hit);
        // Like cameras that are switched: a few screens go on to something else with every beat.
        if (part_ != One)
            for (size_t c = 0; c < columns_.size(); ++c)
                for (size_t i = 0; i < columns_[c].items.size(); ++i)
                    if ((beat_ + columns_[c].items[i].phase) % 8 == 0) pickFor(c, i);
    }
    const bool now = hit > 0.55f;
    if (part_ == One && ((since_ > 6.5 && now) || since_ > 9)) { to(Rise); if (cuts) sinceFlare_ = 0; }
    if (part_ == Rise && since_ > 3.2) to(Full);
    if (part_ == Full && ((since_ > 6 && now) || since_ > 9)) to(Split);

    rise_ = part_ == One ? 0.f : std::min(1.f, rise_ + float(dt) / 3.0f);
    split_ = part_ == Split ? towards(split_, 1, dt, cuts ? 0.9 : 2.5) : 0.f;
    slide_ += float(dt) * split_ * (0.35f + 0.65f * loud + 1.6f * push_);

    flare = cuts ? 0.9f * float(std::exp(-sinceFlare_ / 0.22)) : 0.f;
    haze = towards(haze, (0.30f + (part_ == One ? 0.35f : 0.f) + 0.35f * bass_) * (0.25f + 0.75f * bright), dt, 0.12);
    beam = part_ == Rise ? smooth(float(since_) / 0.5f) * (1 - smooth((float(since_) - 1.6f) / 1.2f)) : towards(beam, 0, dt, 0.3);

    screens.clear();
    // The large one: comes up from below, stays a while in the middle, leaves upwards when the wall comes.
    if (part_ == One || (part_ == Rise && since_ < 2)) {
        if (part_ == One) oneUp_ = -2.6f * (1 - smooth(float(since_) / 3.6f)) + 0.035f * float(since_);
        else oneUp_ += float(dt) * (0.4f + 5.f * float(since_));
        const float half = 1.32f * (1 + 0.02f * bass_), level = bright * (0.92f + 0.2f * bass_), sway = float(std::sin(t_ * 0.4));
        show(contents_[0], 1, 0.f, oneUp_, half, half, 5.0f, 0.02f * sway, level, 0);
        // The title on one side of it and the artist on the other, smaller, a little later.
        for (int k = 0; k < 2; ++k) {
            if (beside_[k] < 0) continue;
            const Content& c = contents_[size_t(beside_[k])];
            const float w = std::min(k ? 0.80f : 0.92f, 0.75f * c.aspect), x = k ? 2.42f : -2.50f;
            show(c, 2 + k, x / 5.2f, oneUp_ * (k ? 1.25f : 1.5f) + (k ? 0.55f : -0.50f), w, w / c.aspect * 1.12f + 0.03f, k ? 5.6f : 5.2f, (k ? -0.03f : 0.04f) + 0.015f * sway, level * 0.9f, 0);
        }
    }
    if (rise_ > 0) {
        const float since = float(sinceHit_);
        auto lit = [&](int id, float& white) { // how bright a screen is
            white = 0;
            if (part_ != Split) {
                const float turn = pick(id, 190 + beat_) < 0.45f ? 1.f : 0.f;
                return 0.66f + (cuts_ ? 0.55f : 0.15f) * strong_ * turn * float(std::exp(-since / 0.16));
            }
            // With every beat others. Now and then all of them, for one beat.
            auto on = [&](int n) { return n % 12 == 0 || pick(id, 200 + n) < (cuts_ ? 0.76f : 0.88f); };
            const bool is = on(beat_), was = on(beat_ - 1);
            const float left = float(std::exp(-since / (cuts_ ? 0.05 : 0.7)));
            const float level = is ? (cuts_ || was ? 1.f : 1 - left) : was ? left : 0.f;
            if (cuts_ && is && strong_ > 0.6f && pick(id, 300 + beat_) < 0.05f) white = 0.8f * float(std::exp(-since / 0.14));
            return level * (0.72f + (cuts_ ? 0.45f : 0.1f) * strong_ * float(std::exp(-since / 0.18)));
        };
        for (size_t n = 0; n < columns_.size(); ++n) {
            Column& c = columns_[n];
            const int key = int(n) + 900;
            const float rise = -(1 - smooth(std::clamp(rise_ * 1.5f - 0.5f * pick(key, 3), 0.f, 1.f))) * 6.8f;
            const float open = 1 + split_ * (0.06f + 0.14f * pick(key, 7)), tall = c.tall * open; // the gaps between its screens
            const float way = n % 2 ? 1.f : -1.f;
            const float move = c.start + float(t_) * 0.05f + way * slide_ * (0.20f + 0.16f / c.half) * (0.6f + 0.8f * pick(key, 8));
            const float radius = kRadius - split_ * (1.1f * pick(key, 12) - 0.55f);
            const float tilt = split_ * 0.16f * (pick(key, 13) - 0.5f);
            for (Item& i : c.items) {
                const float size = 0.975f - split_ * (0.02f + 0.16f * pick(i.id, 4));
                float y = std::fmod(i.y * open + move, tall);
                if (y < 0) y += tall;
                y -= tall / 2; // every column is taller than what can be seen: each screen is there once
                i.now = y;
                if (std::abs(y + rise) > kTall + i.h) continue;
                float white = 0;
                const float level = lit(i.id, white) * bright;
                const float out = split_ * 0.5f * (pick(i.id, 11) - 0.5f);
                show(contents_[size_t(i.content)], i.id, (c.at + i.x) / kRadius, y + rise, i.w * size, i.h * size, radius + out, tilt + split_ * 0.05f * (pick(i.id, 14) - 0.5f), level, white * bright);
            }
        }
    }

    for (auto& r : rocks) r.clear();
    for (Stone& s : stones_) {
        s.at += s.way * float(dt) * (1 + 5 * push_) + QVector3D(s.at.x(), s.at.y(), 0) * (0.10f * push_ * float(dt));
        s.turn += s.speed * float(dt) * (1 + 2 * push_);
        if (s.at.x() > 4.8f) s.at.setX(-4.8f); else if (s.at.x() < -4.8f) s.at.setX(4.8f);
        if (s.at.y() > 3.2f) s.at.setY(-3.2f); else if (s.at.y() < -3.2f) s.at.setY(3.2f);
        if (s.at.z() > 2.2f) s.at.setZ(-3.8f); else if (s.at.z() < -3.8f) s.at.setZ(2.2f);
        const QQuaternion q = QQuaternion::fromAxisAndAngle(s.axis, s.turn);
        rocks[s.form].push_back({{s.at.x(), s.at.y(), s.at.z()}, s.size, {q.x(), q.y(), q.z(), q.scalar()}, {s.shape.x(), s.shape.y(), s.shape.z()}, s.seed});
    }
}

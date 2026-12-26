#include "Bird.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <random>

namespace {
constexpr float kPi = 3.14159265f;
using V3 = std::array<float, 3>;
V3 operator+(const V3& a, const V3& b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
V3 operator-(const V3& a, const V3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
V3 operator*(const V3& a, float s) { return {a[0] * s, a[1] * s, a[2] * s}; }
float dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 cross(const V3& a, const V3& b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
V3 unit(const V3& a) { return a * (1 / std::max(1e-9f, std::sqrt(dot(a, a)))); }
float ss(float a, float b, float x) { x = std::clamp((x - a) / (b - a), 0.f, 1.f); return x * x * (3 - 2 * x); }
float mix(float a, float b, float x) { return a + (b - a) * x; }

// A smooth line through rows of numbers, evenly spaced.
template <size_t N> std::array<float, N> along(const std::vector<std::array<float, N>>& k, float x)
{
    const float y = std::clamp(x, 0.f, 1.f) * float(k.size() - 1);
    const int i = std::min(int(y), int(k.size()) - 2);
    const float f = y - float(i);
    auto at = [&](int j) { return k[size_t(std::clamp(j, 0, int(k.size()) - 1))]; };
    const auto a = at(i - 1), b = at(i), c = at(i + 1), d = at(i + 2);
    std::array<float, N> o{};
    for (size_t n = 0; n < N; ++n) o[n] = b[n] + 0.5f * f * (c[n] - a[n] + f * (2 * a[n] - 5 * b[n] + 4 * c[n] - d[n] + f * (3 * (b[n] - c[n]) + d[n] - a[n])));
    return o;
}
// The same through (x, value) pairs that need not be evenly spaced; straight between them is good enough here.
template <size_t N> std::array<float, N> table(const std::vector<std::array<float, N>>& k, float x)
{
    size_t i = 0;
    while (i + 2 < k.size() && k[i + 1][0] <= x) ++i;
    const float f = std::clamp((x - k[i][0]) / (k[i + 1][0] - k[i][0]), 0.f, 1.f);
    std::array<float, N> o{};
    for (size_t n = 0; n < N; ++n) o[n] = mix(k[i][n], k[i + 1][n], f);
    return o;
}

// The front edge of the wing at rest, seen from above: x out, z forward, and which way it runs. As wing() in ph_pose.glsl with every angle 0.
struct Bone { float x, z, turn; };
Bone boneAt(float y)
{
    auto sweep = [](float b) { return mix(.36f, -.04f, ss(.04f, .30f, b)) - .34f * ss(.28f, .50f, b); };
    Bone o{.034f, .062f, sweep(y)};
    const int n = 40;
    for (int i = 0; i < n; ++i) { const float a = sweep(y * (float(i) + .5f) / n); o.x += std::cos(a) * y / n; o.z += std::sin(a) * y / n; }
    return o;
}
}

std::array<float, 3> Bird::headAt(float along, float up, float aside)
{
    return {aside * kHeadLong, .034f + up * kHeadLong, .072f + (1 - along) * kHeadLong};
}

void Bird::make()
{
    feather_.clear(); skin_.clear(); index_.clear();
    wings();
    body();
    head();
    legs();
    std::stable_partition(feather_.begin(), feather_.end(), [](const Feather& f) { return f.a[3] < .5f || std::abs(f.a[3] - 3) < .5f || std::abs(f.a[3] - 1) < .5f && f.b[3] > .11f; });
    long_ = int(std::count_if(feather_.begin(), feather_.end(), [](const Feather& f) { return f.a[3] < .5f || std::abs(f.a[3] - 3) < .5f || std::abs(f.a[3] - 1) < .5f && f.b[3] > .11f; }));
}

// The wings. Where every long feather starts on the bone and where its tip lies, on the bird spread flat (half spans from between the shoulders: out, forward).
void Bird::wings()
{
    std::mt19937 rng(23);
    std::uniform_real_distribution<float> uni(0.f, 1.f);
    using Row = std::array<float, 3>; // on the bone, tip out, tip forward (from the shoulders)
    static const std::vector<Row> flight = {
        {.050f, .072f, -.185f}, {.075f, .098f, -.222f}, {.100f, .124f, -.268f}, {.125f, .150f, -.300f}, {.150f, .175f, -.308f}, {.175f, .199f, -.286f}, {.197f, .217f, -.226f},
        {.212f, .240f, -.164f}, {.228f, .266f, -.162f}, {.245f, .296f, -.180f}, {.263f, .332f, -.212f}, {.282f, .368f, -.243f}, {.303f, .412f, -.257f}, {.325f, .460f, -.265f}, {.348f, .528f, -.264f},
        {.371f, .600f, -.258f}, {.394f, .668f, -.250f}, {.416f, .735f, -.236f}, {.437f, .798f, -.203f}, {.456f, .850f, -.160f}, {.472f, .884f, -.108f}, {.485f, .930f, -.048f}, {.495f, .972f, .020f}, {.500f, 1.000f, .098f}, {.500f, .993f, .163f}};
    static const std::vector<Row> greater = {
        {.045f, .060f, -.115f}, {.080f, .090f, -.145f}, {.115f, .124f, -.170f}, {.150f, .160f, -.186f}, {.180f, .194f, -.165f}, {.210f, .232f, -.124f}, {.245f, .290f, -.118f},
        {.275f, .350f, -.132f}, {.310f, .422f, -.147f}, {.345f, .500f, -.151f}, {.380f, .562f, -.131f}, {.420f, .625f, -.100f}, {.450f, .668f, -.072f}, {.472f, .705f, -.044f}, {.490f, .728f, -.016f}, {.500f, .745f, .014f}};
    static const std::vector<Row> median = {
        {.040f, .052f, -.078f}, {.100f, .104f, -.110f}, {.155f, .160f, -.133f}, {.210f, .222f, -.092f}, {.255f, .282f, -.078f}, {.300f, .362f, -.096f}, {.350f, .436f, -.108f}, {.420f, .522f, -.040f}, {.470f, .580f, .022f}};
    static const std::vector<Row> lesser = {
        {.030f, .040f, -.050f}, {.100f, .104f, -.066f}, {.155f, .160f, -.078f}, {.210f, .220f, -.052f}, {.260f, .282f, -.034f}, {.310f, .352f, -.038f}, {.360f, .418f, -.045f}, {.420f, .492f, -.010f}, {.480f, .555f, .026f}};
    auto lay = [&](float side, float bone, float tx, float tz, float what, float face, float e, float lift, float behind, float wide, float shade, float heat, float sharp, float curl) {
        const Bone b = boneAt(bone);
        const float ax = std::cos(b.turn), az = std::sin(b.turn), dx = tx - b.x - az * behind, dz = tz + .062f - .012f - b.z + ax * behind;
        const float out = dx * ax + dz * az, back = dx * az - dz * ax;
        feather_.push_back({{side, bone, behind, what}, {std::atan2(out, back), lift, curl, std::sqrt(out * out + back * back)}, {face, e, 0, wide}, {uni(rng), shade, heat, sharp}});
    };
    for (float side : {-1.f, 1.f}) {
        for (size_t i = 0; i < flight.size(); ++i) {
            const Row& r = flight[i];
            const float e = float(i) / float(flight.size() - 1), hand = ss(.36f, .75f, e), j = .012f;
            lay(side, r[0], r[1] + j * (uni(rng) - .5f), r[2] + j * (uni(rng) - .5f), Flight, 0, e, (i % 2 ? .0010f : -.0010f), .004f, mix(.0245f, .0225f, hand) - .003f * ss(.9f, 1.f, e), .3f + .6f * uni(rng), 1.f, mix(.34f, .52f, hand), .05f + .10f * hand);
            if (i + 1 < flight.size() && i > 0) { // a second set between them, shorter, seen through the gaps
                const Row& n = flight[i + 1];
                const float k = .86f + .05f * uni(rng), m = .5f;
                const Bone b = boneAt(mix(r[0], n[0], m));
                lay(side, mix(r[0], n[0], m), mix(b.x, mix(r[1], n[1], m), k), mix(b.z - .05f, mix(r[2], n[2], m), k), Flight, 0, e + .02f, .0042f, .004f, mix(.0225f, .0200f, hand), .15f + .5f * uni(rng), .6f, .40f, .05f + .08f * hand);
            }
        }
        for (float face : {-1.f, 1.f}) {
            // Rows that lie over each other like tiles: tips between two of the lines above, off the surface, only their last part long.
            auto rows = [&](const std::vector<Row>& nearer, const std::vector<Row>& farther, float part, int n, float lift, float longest, float wide, float sharp, float spread, float heat) {
                for (int i = 0; i < n; ++i) {
                    const float x = (float(i) + .5f + .5f * (uni(rng) - .5f)) / float(n);
                    const Row p = along<3>(nearer, x), q = along<3>(farther, x);
                    const Row r = {mix(p[0], q[0], part), mix(p[1], q[1], part), mix(p[2], q[2], part)};
                    const float hand = ss(.24f, .40f, r[0]), thin = 1 - .40f * hand;
                    lay(side, std::clamp(r[0], .01f, .5f), r[1] + spread * (uni(rng) - .5f), r[2] + spread * (uni(rng) - .5f), Covert, face, x, face * lift * thin, .003f, wide * (1.f - .10f * hand) * (.90f + .2f * uni(rng)), uni(rng), heat * (.55f + .7f * uni(rng)), sharp, .04f * hand);
                    Feather& f = feather_.back();
                    f.c[2] = std::max(0.f, f.b[3] - longest * (1 + .55f * hand) * (.9f + .2f * uni(rng)));
                    f.b[3] -= f.c[2];
                }
            };
            // Over the hand the long ones lie in several layers, each a little shorter: slender, close together, every one with its own fire.
            for (int layer = 0; layer < 3; ++layer) {
                const int n = 21 - layer;
                for (int i = 0; i < n; ++i) {
                    const float x = mix(.44f - .05f * float(layer), .995f, (float(i) + .5f + .6f * (uni(rng) - .5f)) / float(n)), part = .72f - .23f * float(layer) + .10f * (uni(rng) - .5f), hand = ss(.45f, .75f, x);
                    const Row p = along<3>(greater, x), q = along<3>(flight, x);
                    lay(side, std::clamp(mix(p[0], q[0], .5f), .01f, .5f), mix(p[1], q[1], part) + .010f * (uni(rng) - .5f), mix(p[2], q[2], part) + .010f * (uni(rng) - .5f), Covert, face, x, face * (.0026f + .0007f * float(layer)) * (1 - .4f * hand), .003f, mix(.0165f, .0135f, hand) * (.85f + .3f * uni(rng)), uni(rng), .75f + .5f * uni(rng), .62f, .05f + .06f * hand);
                    Feather& f = feather_.back();
                    f.c[2] = std::max(0.f, f.b[3] - .215f * (.85f + .3f * uni(rng)));
                    f.b[3] -= f.c[2];
                }
            }
            rows(median, greater, 1.f, 32, 0.0042f, .082f, .0190f, .46f, .010f, .9f);
            rows(median, greater, .55f, 34, 0.0058f, .070f, .0165f, .46f, .010f, .8f);
            rows(median, greater, .08f, 38, 0.0073f, .060f, .0145f, .46f, .010f, .8f);
            rows(lesser, median, .55f, 42, 0.0087f, .056f, .0142f, .46f, .010f, .85f);
            rows(lesser, median, .08f, 48, 0.0099f, .050f, .0128f, .46f, .010f, .85f);
        }
        // Small ones like scales over the arm, five rows of them, above and below; the last wrap the front edge.
        for (float face : {-1.f, 1.f}) for (int row = 0; row < 5; ++row) {
            const int n = 36 + 5 * row;
            for (int i = 0; i < n; ++i) {
                const float x = .012f + .485f * (float(i) + .5f * float(row % 2) + .45f * uni(rng)) / float(n), hand = ss(.24f, .42f, x), thin = 1 - .5f * hand, behind = (.036f - .0095f * float(row)) * thin * (.85f + .3f * uni(rng));
                feather_.push_back({{side, x, behind, Covert}, {.25f * hand + .16f * float(row) + .30f * (uni(rng) - .5f), face * (.0108f + .0005f * float(row) + .0016f * (uni(rng) - .5f)) * thin, 0, (.036f - .003f * float(row)) * (.85f + .35f * uni(rng)) * (1 + .5f * hand)}, {face, -1, 0, (.0106f - .0008f * float(row)) * (.85f + .3f * uni(rng))}, {uni(rng), uni(rng), .35f + .6f * uni(rng), .15f + .35f * uni(rng)}});
            }
        }
        for (float face : {-1.f, 1.f}) for (int row = 0; row < 3; ++row) for (int i = 0; i < 58; ++i) { // they start at the front edge and lie round it over either face
            const float x = .004f + .494f * (float(i) + .5f * float(row % 2) + .6f * uni(rng)) / 58.f, thin = 1 - .55f * ss(.24f, .5f, x);
            feather_.push_back({{side, x, (.002f - .0035f * float(row)) * thin, Edge}, {.95f + .55f * (uni(rng) - .5f), face * (.0084f - .0034f * float(row) + .0016f * (uni(rng) - .5f)) * thin, 0, (.030f - .003f * float(row)) * (.85f + .35f * uni(rng))}, {face, -1, float(row), .0076f * (.75f + .25f * thin) * (.85f + .35f * uni(rng))}, {uni(rng), uni(rng), .35f + .6f * uni(rng), .15f + .35f * uni(rng)}});
        }
        // The thumb's feathers, standing off in front of the hand.
        lay(side, .372f, .610f, .072f, Alula, 0, .9f, .012f, -.002f, .0140f, .6f, .6f, .5f, -.12f);
        lay(side, .368f, .560f, .052f, Alula, 0, .8f, .013f, -.001f, .0140f, .5f, .6f, .5f, -.08f);
        lay(side, .364f, .505f, .040f, Alula, 0, .7f, .014f, 0, .0135f, .4f, .6f, .4f, -.05f);
    }
}

namespace {
struct Ring { float z, wide, high, y; }; // the body from the neck to the tail's end
const std::vector<std::array<float, 4>> kBody = {
    {-.460f, .0050f, .0050f, .000f}, {-.350f, .0095f, .0090f, .000f}, {-.260f, .0145f, .0135f, .000f}, {-.205f, .0205f, .0190f, .001f}, {-.165f, .0320f, .0290f, .000f}, {-.125f, .0450f, .0410f, -.003f},
    {-.080f, .0520f, .0500f, -.006f}, {-.030f, .0590f, .0580f, -.009f}, {.020f, .0590f, .0580f, -.007f}, {.050f, .0460f, .0470f, .002f}, {.072f, .0315f, .0330f, .008f}, {.098f, .0225f, .0240f, .019f}};
}

void Bird::body()
{
    std::mt19937 rng(41);
    std::uniform_real_distribution<float> uni(0.f, 1.f);
    auto put = [&](V3 at, V3 dir, V3 up, float what, float len, float wide, float heat, float sharp) { dir = unit(dir); feather_.push_back({{at[0], at[1], at[2], what}, {dir[0], dir[1], dir[2], len}, {up[0], up[1], up[2], wide}, {uni(rng), uni(rng), heat, sharp}}); };
    // Rows of scales, each hiding the roots of the row behind it.
    for (float z = -.200f; z < .096f; z += mix(.0088f, .0036f, ss(.030f, .075f, z))) {
        const auto r = table<4>(kBody, z);
        const float neck = ss(-.005f, .055f, z), rump = ss(-.10f, -.18f, z);
        const int n = int(2 * kPi * r[1] / mix(.0076f, .0034f, neck));
        const float turn = uni(rng) * 6.28f, wider = std::max(0.f, (table<4>(kBody, z - .02f)[1] - r[1]) / .02f); // where the body widens they follow it
        for (int i = 0; i < n; ++i) {
            const float a = turn + 2 * kPi * (float(i) + .5f * uni(rng)) / float(n), c = std::cos(a), s = std::sin(a), out = .10f + .16f * uni(rng) + .10f * rump + 1.15f * wider;
            put({c * r[1], r[3] + s * r[2], z + .010f * (uni(rng) - .5f)}, {c * out, s * out, -1}, {c, s, .2f}, neck > .5f ? Neck : Body,
                mix(.052f, .0135f, neck) * (.75f + .6f * uni(rng)) * (1 + .4f * rump), mix(.0066f, .0030f, neck) * (.80f + .4f * uni(rng)), .25f + .55f * uni(rng), mix(.86f, .62f, neck));
        }
    }
    // Over the breast, when it hangs before the sky with its neck bent back, a full bib of larger feathers (.333: only then, ph_feather.vert).
    for (int row = 0; row < 17; ++row) {
        const float z = .092f - .0066f * float(row); const auto r = table<4>(kBody, z); const int n = 26;
        for (int i = 0; i < n; ++i) {
            const float a = kPi + kPi * (float(i) + .5f * float(row % 2) + .5f * uni(rng)) / float(n), c = std::cos(a), s = std::sin(a);
            put({c * r[1] * 1.03f, r[3] + s * r[2] * 1.03f, z}, {c * .16f, s * .16f, -1}, {c, s, .2f}, Body, .036f * (.75f + .6f * uni(rng)), .0112f * (.8f + .5f * uni(rng)), .3f + .6f * uni(rng), .333f);
        }
    }
    // The stiff quills that stand off both flanks like ribs, one apart from the other, and the feathered thighs behind them.
    for (float side : {-1.f, 1.f}) for (int row = 0; row < 2; ++row) for (int i = row; i < 8; ++i) {
        const float x = (float(i) - .5f * float(row)) / 7, z = mix(-.040f, -.166f, x) + .005f * (uni(rng) - .5f), r = table<4>(kBody, z)[1], back = mix(.22f, 1.15f, x) + .14f * (uni(rng) - .5f), high = (row ? -.10f : .04f) + .05f * (uni(rng) - .5f);
        put({side * r * .72f, -.010f - .010f * float(row), z}, {side, high, -back}, {0, 1, 0}, Rump, (row ? .072f : .116f) * mix(.86f, 1.06f, uni(rng)) * (1 - .22f * x), row ? .0060f : .0074f, .45f + .5f * uni(rng), .62f);
    }
    for (float side : {-1.f, 1.f}) for (int ring = 0; ring < 4; ++ring) for (int i = 0; i < 9; ++i) {
        const float a = 2 * kPi * (float(i) + .5f * float(ring % 2) + .4f * uni(rng)) / 9.f, c = std::cos(a), s = std::sin(a), wide = .0155f - .0022f * float(ring);
        put({side * .031f + c * wide, -.012f + s * wide, -.128f - .015f * float(ring)}, {c * .22f + side * .10f, s * .22f, -1}, {c, s, .1f}, Body, .040f * (.8f + .5f * uni(rng)), .0074f, .3f + .5f * uni(rng), .85f);
    }
    for (float z = -.462f; z < -.190f; z += .0066f) { // the tail's stalk
        const auto r = table<4>(kBody, z);
        const int n = std::max(7, int(2 * kPi * r[1] / .0074f));
        const float turn = uni(rng) * 6.28f;
        for (int i = 0; i < n; ++i) { const float a = turn + 2 * kPi * (float(i) + .4f * uni(rng)) / float(n), c = std::cos(a), s = std::sin(a); put({c * r[1], r[3] + s * r[2], z}, {c * .20f, s * .20f, -1}, {c, s, .15f}, Stalk, .026f * (.8f + .5f * uni(rng)), .0055f, .25f + .5f * uni(rng), .35f); }
    }
    // The fan at its end: like a leaf, the longest in the middle, the first ones short and standing off to the sides.
    // Four layers of leaves, the longest behind and upright, each nearer one shorter and spread wider; every leaf stands by itself.
    struct Layer { int n; float open, reach, wide, off; };
    for (const Layer& l : {Layer{8, .60f, .314f, .0145f, .000f}, Layer{9, .98f, .233f, .0118f, .0030f}, Layer{10, 1.32f, .152f, .0096f, .0060f}, Layer{10, 1.60f, .094f, .0076f, .0090f}}) for (int i = 0; i < l.n; ++i) for (float face : {-1.f, 1.f}) {
        if (l.off == 0 && face < 0) continue;
        const float x = (float(i) + .5f + .22f * (uni(rng) - .5f)) / float(l.n) * 2 - 1, a = x * l.open, len = l.reach * (1 - .32f * x * x + (l.off == 0 ? .44f * std::exp(-38.f*x*x) : 0.f)) * (.94f + .12f * uni(rng));
        put({std::sin(a) * .007f, face * l.off, -.452f + .5f * l.off}, {std::sin(a), face * (.015f + 9.f * l.off) + .02f * (uni(rng) - .5f), -std::cos(a)}, {0, 1, 0}, Fan, len, l.wide * (.92f + .16f * uni(rng)), .40f + .55f * uni(rng), .74f);
    }
    // Two swept rows of scapular feathers bridge the back and wing root.
    for (float side : {-1.f,1.f}) for (int i=0;i<15;++i) {
        const float u=float(i)/14.f;
        put({side*(.022f+.021f*u),.044f-.018f*u,.046f-.093f*u},
            {side*(.52f-.26f*u),.086f-.22f*u,-1.f},{side*.38f,1,.09f},
            Body,.106f+.037f*std::sin(kPi*u),.011f,.73f+.22f*u,.65f);
    }
    // Paired upper tail coverts. Shorter vanes fill the base and
    // longer central ones taper into the fan when viewed from above.
    for (float side : {-1.f,1.f}) for (int row=0;row<5;++row) {
        for (int j=0;j<4;++j) {
            const float u=float(row)/4.f, f=float(j)/3.f;
            put({side*(.004f+.017f*f)*(1.f-.48f*u),.021f-.010f*u-.008f*f,-.145f-.047f*row},
                {side*(.025f+.115f*f),.018f-.038f*f,-1.f},{side*.22f,1,.02f},
                Rump,.157f-.049f*f+.009f*std::sin(2.f*row+j),.010f-.002f*f,.52f+.12f*f,.76f);
        }
    }
    // The hide under it all, so that no sky shows through.
    const uint32_t first = uint32_t(skin_.size());
    const int M = 40, K = 20;
    for (int j = 0; j <= M; ++j) {
        const float z = mix(-.460f, .098f, float(j) / M);
        const auto r = table<4>(kBody, z);
        for (int i = 0; i <= K; ++i) { const float a = 2 * kPi * float(i) / K, c = std::cos(a), s = std::sin(a); const float slim = mix(.97f, .74f, ss(.030f, .062f, z)); skin_.push_back({{c * r[1] * slim, r[3] + s * r[2] * slim, z}, {c, s, 0}, {float(i) / K, float(j) / M}, Hide, 0}); }
    }
    for (int j = 0; j < M; ++j) for (int i = 0; i < K; ++i) { const uint32_t a = first + uint32_t(j * (K + 1) + i), b = a + 1, c = a + K + 1, d = c + 1; for (uint32_t q : {a, b, c, b, d, c}) index_.push_back(q); }
}

namespace {
// Skins a row of rings: each goes through a point at the top and one at the bottom of the side view and is `wide` to either side.
constexpr float kEye = .726f; // how far back the eye sits
struct Loft {
    std::vector<std::array<float, 5>> ring; // top (along, up), bottom (along, up), half its width
    float full;                             // 1 an ellipse, more: fuller towards the edge below
    V3 at(float u, float a) const // a: 0 the top .. pi the bottom .. 2 pi
    {
        const auto r = along<5>(ring, u);
        const float d = (1 - std::cos(a)) / 2, s = std::sin(a), w = std::copysign(std::pow(std::abs(s), full), s) * r[4];
        return {mix(r[0], r[2], d), mix(r[1], r[3], d), w};
    }
};
}

void Bird::head()
{
    std::mt19937 rng(7);
    std::uniform_real_distribution<float> uni(0.f, 1.f);
    // Read off the 4K recording where the head stands sideways before the sky (its second 2.2): lengths from the beak's front to the back of the head.
    const Loft upper{{{.500f, .172f, .700f, -.066f, .150f}, {.440f, .180f, .610f, -.062f, .146f}, {.400f, .181f, .545f, -.064f, .139f}, {.333f, .171f, .440f, -.086f, .126f}, {.240f, .134f, .330f, -.112f, .108f}, {.148f, .079f, .250f, -.150f, .087f},
                       {.065f, -.005f, .196f, -.188f, .064f}, {.015f, -.079f, .166f, -.232f, .045f}, {.000f, -.144f, .142f, -.262f, .029f}, {.0185f, -.218f, .124f, -.282f, .015f}, {.072f, -.268f, .112f, -.294f, .002f}}, .74f};
    const Loft lower{{{.680f, -.030f, .590f, -.290f, .130f}, {.540f, -.030f, .490f, -.250f, .122f}, {.430f, -.045f, .420f, -.232f, .108f}, {.345f, -.070f, .345f, -.262f, .088f}, {.270f, -.110f, .275f, -.250f, .062f}, {.205f, -.165f, .222f, -.212f, .024f}}, .75f};
    const Loft skull{{{.448f, .166f, .640f, -.078f, .138f}, {.500f, .204f, .555f, -.205f, .160f}, {.590f, .243f, .535f, -.292f, .186f}, {.710f, .250f, .620f, -.340f, .206f}, {.820f, .220f, .725f, -.372f, .214f},
                       {.915f, .146f, .810f, -.408f, .212f}, {.985f, .030f, .860f, -.480f, .214f}, {1.025f, -.110f, .900f, -.560f, .218f}, {1.050f, -.270f, .935f, -.650f, .222f}}, .90f};
    auto mesh = [&](const Loft& l, int M, int K, float kind, std::function<V3(V3, float, float)> shift = {}, float last = 1) {
        const uint32_t first = uint32_t(skin_.size());
        auto at = [&](float u, float a) { V3 p = l.at(u, a); return shift ? shift(p, u, a) : p; };
        for (int j = 0; j <= M; ++j) for (int i = 0; i <= K; ++i) {
            const float u = float(j) / float(M), a = 2 * kPi * float(i) / float(K);
            const V3 p = at(u * last, a), du = at(std::min(1.f, u * last + .004f), a) - at(std::max(0.f, u * last - .004f), a), da = at(u * last, a + .02f) - at(u * last, a - .02f);
            const std::array<float, 3> q = headAt(p[0], p[1], p[2]);
            V3 n = unit(cross({da[2], da[1], -da[0]}, {du[2], du[1], -du[0]}));
            const auto r = along<5>(l.ring, u * last);
            const V3 out = {p[2], p[1] - (r[1] + r[3]) / 2, -(p[0] - (r[0] + r[2]) / 2)};
            if (dot(n, out) < 0) n = n * -1.f;
            skin_.push_back({{q[0], q[1], q[2]}, {n[0], n[1], n[2]}, {p[0], p[1]}, kind, 1});
        }
        for (int j = 0; j < M; ++j) for (int i = 0; i < K; ++i) { const uint32_t a = first + uint32_t(j * (K + 1) + i), b = a + 1, c = a + uint32_t(K) + 1, d = c + 1; for (uint32_t q : {a, b, c, b, d, c}) index_.push_back(q); }
    };
    mesh(upper, 72, 56, Horn, [](V3 p, float u, float a) { // small teeth along the cutting edge, and the cere standing a little higher than the horn
        const float edge = ss(2.5f, 3.0f, a) * ss(3.78f, 3.28f, a), k = p[0], tooth = std::max({0.f, 1 - std::abs(k - .262f) / .020f, 1 - std::abs(k - .318f) / .024f, .75f - std::abs(k - .400f) / .030f});
        p[1] -= edge * tooth * .034f;
        const float line = .389f + .115f * ss(.11f, -.03f, p[1]) + .08f * ss(-.01f, -.06f, p[1]) + .006f * std::sin(p[1] * 63), up = ss(line - .016f, line + .016f, k);
        p[2] *= 1 + .035f * up; p[1] += .004f * up * std::cos(a);
        (void)u;
        return p;
    });
    const size_t from = skin_.size();
    mesh(lower, 40, 40, Horn);
    for (size_t i = from; i < skin_.size(); ++i) skin_[i].uv[0] += 10; // so that the shader knows it: it lies in the shade
    mesh(skull, 48, 48, Hide, [](V3 p, float, float) { // the eyes lie in hollows, under a ridge
        const float d = std::hypot((p[0] - kEye) / 1.15f, p[1] - .060f), hollow = std::exp(-d * d / (.085f * .085f)), ridge = std::exp(-std::pow((p[1] - .158f - .10f * (p[0] - kEye)) / .032f, 2.f)) * ss(.50f, .60f, p[0]) * ss(.90f, .78f, p[0]);
        p[2] *= 1 - .10f * hollow + .07f * ridge;
        if (p[1] > -.13f && p[1] < .17f) p[2] *= 1 - .24f * ss(.03f, -.03f, p[0] - (.455f + 1.04f * (.165f - p[1]) - .012f));
        return p;
    }, .80f); // the neck goes on from there
    for (float side : {-1.f, 1.f}) { // the eyeballs
        const uint32_t first = uint32_t(skin_.size());
        const int M = 24, K = 32;
        for (int j = 0; j <= M; ++j) for (int i = 0; i <= K; ++i) {
            const float t = kPi * float(j) / M, a = 2 * kPi * float(i) / K, R = .074f;
            const V3 n = {std::sin(t) * std::cos(a), std::sin(t) * std::sin(a), std::cos(t)}; // along, up, aside
            const auto q = headAt(kEye + R * n[0], .060f + R * n[1], side * (.140f + R * n[2]));
            skin_.push_back({{q[0], q[1], q[2]}, {side * n[2], n[1], -n[0]}, {n[0], n[1]}, Eyeball, 1});
        }
        for (int j = 0; j < M; ++j) for (int i = 0; i < K; ++i) { const uint32_t a = first + uint32_t(j * (K + 1) + i), b = a + 1, c = a + uint32_t(K) + 1, d = c + 1; for (uint32_t q : {a, b, c, b, d, c}) index_.push_back(q); }
    }
    // Feathers over the skull: fine round the beak and the eye, longer over the crown, ragged and standing off at the back.
    // The horn runs back in a wedge to the corner of the mouth, under the eye: nothing grows on it, and the cheek lies behind it.
    auto bare = [](float along, float up) { return up > -.115f && up < .16f && along < .455f + 1.04f * (.165f - up) - .012f; };
    auto grow = [&](int n, float u0, float u1, float what, std::function<void(float, float, float&, float&, float&, float&)> how) {
        for (int i = 0; i < n; ++i) {
            const float u = mix(u0, u1, (float(i) + uni(rng)) / float(n)), a = std::fmod(float(i) * 2.399963f + .35f * uni(rng), 2 * kPi);
            const V3 p = skull.at(u, a), du = skull.at(std::min(1.f, u + .01f), a) - skull.at(std::max(0.f, u - .01f), a), da = skull.at(u, a + .02f) - skull.at(u, a - .02f);
            const float d = std::hypot((p[0] - kEye) / 1.2f, p[1] - .060f);
            if (std::abs(p[2]) > .06f && d < .086f) continue; // not over the eye
            if (bare(p[0], p[1])) continue;
            V3 back = unit({du[2], du[1], -du[0]}), nor = unit(cross({da[2], da[1], -da[0]}, {du[2], du[1], -du[0]}));
            const V3 out = {p[2], p[1] + .05f, -(p[0] - .72f)};
            if (dot(nor, out) < 0) nor = nor * -1.f;
            float len = .02f, wide = .005f, stand = .25f, sharp = .5f;
            how(u, std::cos(a), len, wide, stand, sharp);
            if (d < .24f) { // round the eye they part and run past it
                const V3 off = {p[2] > 0 ? .1f : -.1f, p[1] - .060f, -(p[0] - kEye)};
                back = unit(back + unit(off) * (.9f * ss(.24f, .10f, d)));
                len *= mix(.45f, 1.f, ss(.10f, .24f, d)); wide *= mix(.55f, 1.f, ss(.10f, .24f, d));
            }
            const V3 dir = unit(back + nor * (stand * (.6f + .8f * uni(rng))) + V3{uni(rng) - .5f, uni(rng) - .5f, uni(rng) - .5f} * .22f);
            const auto q = headAt(p[0], p[1], p[2]);
            feather_.push_back({{q[0], q[1], q[2], what}, {dir[0], dir[1], dir[2], len * (.75f + .5f * uni(rng))}, {nor[0], nor[1], nor[2], wide * (.85f + .3f * uni(rng))}, {uni(rng), uni(rng), .10f + .30f * uni(rng), sharp}});
        }
    };
    grow(420, .02f, .16f, Bristle, [](float u, float, float& len, float& wide, float& stand, float& sharp) { len = mix(.0065f, .0100f, u / .16f); wide = .00075f; stand = .55f; sharp = 1.f; });
    grow(2600, .10f, .46f, Head, [](float u, float top, float& len, float& wide, float& stand, float& sharp) { const float x = ss(.10f, .46f, u); len = mix(.0062f, .0105f, x) * (1 + .2f * top); wide = mix(.0011f, .0019f, x); stand = .13f; sharp = .42f; });
    grow(1900, .40f, .80f, Head, [](float u, float top, float& len, float& wide, float& stand, float& sharp) { const float x = ss(.42f, .80f, u); len = mix(.0110f, .0210f, x); wide = mix(.0019f, .0034f, x); stand = mix(.14f, .22f, ss(.0f, .9f, top)); sharp = .45f; });
    grow(900, .74f, .90f, Head, [](float u, float, float& len, float& wide, float& stand, float& sharp) { const float x = ss(.74f, .90f, u); len = mix(.0210f, .0290f, x); wide = mix(.0034f, .0052f, x); stand = .22f; sharp = .42f; });
    for (int i = 0; i < 90; ++i) { // at the back of the head pointed ones stand off, a little apart
        const float u = mix(.50f, .80f, uni(rng)), a = 1.5f * (uni(rng) * 2 - 1);
        const V3 p = skull.at(u, a), n = unit({p[2], p[1] + .02f, -(p[0] - .60f) * .8f});
        const auto q = headAt(p[0], p[1], p[2]);
        const V3 dir = unit(V3{0, -.10f, -1.f} + n * (.25f + .45f * uni(rng)) + V3{(uni(rng) - .5f) * .3f, (uni(rng) - .5f) * .2f, 0});
        feather_.push_back({{q[0], q[1], q[2], Head}, {dir[0], dir[1], dir[2], .021f + .017f * uni(rng)}, {n[0], n[1], n[2], .0021f}, {uni(rng), uni(rng), .2f, .95f}});
    }
    for (int i = 0; i < 270; ++i) { // the crest: long single spikes, over the crown and down both sides of the back of its head, clear of the eyes
        const float u = mix(.27f, .64f, uni(rng)), a = 2.05f * (uni(rng) * 2 - 1);
        const V3 p = skull.at(u, a), n = unit({p[2], p[1] + .02f, -(p[0] - .60f) * .8f});
        if (std::hypot((p[0] - kEye) / 1.2f, p[1] - .060f) < .112f && std::abs(p[2]) > .06f) continue;
        const auto q = headAt(p[0], p[1], p[2]);
        const V3 dir = unit(V3{0, .16f, -1.f} + n * (.55f + 1.10f * uni(rng)) + V3{(uni(rng) - .5f) * .35f, (uni(rng) - .5f) * .25f, 0});
        feather_.push_back({{q[0], q[1], q[2], Head}, {dir[0], dir[1], dir[2], (.0125f + .0215f * ss(.27f, .52f, u)) * (.55f + .8f * uni(rng))}, {n[0], n[1], n[2], .0046f}, {uni(rng), uni(rng), .2f + .3f * uni(rng), .93f}});
    }
    for (int i = 0; i < 26; ++i) { // the little knob over the beak's root
        const float a = .30f * (uni(rng) * 2 - 1), u = mix(.29f, .35f, uni(rng)); const V3 p = skull.at(u, a); const auto q = headAt(p[0], p[1], p[2]);
        const V3 dir = unit(V3{(uni(rng) - .5f) * .7f, 1.f, -.35f + .5f * uni(rng)}); feather_.push_back({{q[0], q[1], q[2], Head}, {dir[0], dir[1], dir[2], .0080f * (.6f + .7f * uni(rng))}, {0, .3f, 1, .0030f}, {uni(rng), uni(rng), .2f, .507f}});
    }
}

// The legs, in their own axes from the hip: across, down, to the front. ph_pose.glsl hangs them where they belong.
void Bird::legs()
{
    std::mt19937 rng(3);
    std::uniform_real_distribution<float> uni(0.f, 1.f);
    auto tube = [&](const std::vector<std::array<float, 4>>& way, float side, int M, int K, float kind) { // across, down, front, radius
        const uint32_t first = uint32_t(skin_.size());
        for (int j = 0; j <= M; ++j) {
            const float u = float(j) / float(M);
            const auto p = along<4>(way, u), a = along<4>(way, std::max(0.f, u - .02f)), b = along<4>(way, std::min(1.f, u + .02f));
            const V3 t = unit({b[0] - a[0], b[1] - a[1], b[2] - a[2]}), h = std::abs(t[0]) < .8f ? V3{1, 0, 0} : V3{0, 0, 1}, e = unit(cross(t, h)), f = cross(t, e);
            for (int i = 0; i <= K; ++i) { const float q = 2 * kPi * float(i) / float(K); const V3 n = e * std::cos(q) + f * std::sin(q); skin_.push_back({{p[0] + n[0] * p[3], p[1] + n[1] * p[3], p[2] + n[2] * p[3]}, {n[0], n[1], n[2]}, {float(i) / float(K), u * float(way.size())}, kind, side < 0 ? 2.f : 3.f}); }
        }
        for (int j = 0; j < M; ++j) for (int i = 0; i < K; ++i) { const uint32_t a = first + uint32_t(j * (K + 1) + i), b = a + 1, c = a + uint32_t(K) + 1, d = c + 1; for (uint32_t q : {a, b, c, b, d, c}) index_.push_back(q); }
    };
    // Measured where it hangs before the sky (4.1 .. 7.0 s): a short full thigh, bulging in front, a thin shank from the knee (.056) to the ankle (.112), and a foot like a paw, half closed.
    const std::vector<std::array<float, 4>> kLimb = {{0, -.034f, -.002f, .026f}, {0, -.012f, .003f, .0275f}, {0, .012f, .006f, .0265f}, {0, .034f, .007f, .0215f}, {0, .050f, .004f, .0150f}, {0, .064f, 0, .0108f}, {0, .082f, -.002f, .0092f}, {0, .100f, -.001f, .0090f}, {0, .116f, .002f, .0112f}};
    for (float side : {-1.f, 1.f}) {
        { auto under = kLimb; for (auto& r : under) r[3] *= .86f; tube(under, side, 44, 16, Hide); }
        tube({{0, .104f, 0, .0088f}, {0, .112f, .003f, .0125f}, {0, .121f, .007f, .0158f}, {0, .131f, .009f, .0120f}}, side, 14, 16, Scaly); // the ball of the foot
        for (int k = 0; k < 4; ++k) {
            const float a = k == 3 ? kPi : (float(k) - 1) * .50f, s = std::sin(a), c = std::cos(a), L = k == 1 ? .0250f : k == 3 ? .0150f : .0225f, r = k == 3 ? .0052f : .0078f;
            tube({{s * .003f, .118f, c * .004f, r * 1.02f}, {s * L * .48f, .1205f, c * L * .55f, r * 1.10f}, {s * L * .88f, .1265f, c * L * .92f, r * 1.04f}, {s * L * 1.06f, .1350f, c * L * 1.02f, r * .98f}, {s * L * 1.06f, .1415f, c * L * .98f, r * .60f}}, side, 22, 12, Scaly);
            tube({{s * L * 1.05f, .1385f, c * L * 1.02f, r * .52f}, {s * L * 1.08f, .1455f, c * L * 1.04f, r * .38f}, {s * L * 1.04f, .1515f, c * L * .94f, r * .20f}, {s * L * .96f, .1555f, c * L * .80f, .0002f}}, side, 12, 8, Claw);
        }
        for (float y = -.034f; y < .124f; y += .0040f) { // small feathers like scales, down over the foot's back
            const float x = (y + .034f) / .158f; const auto r = along<4>(kLimb, std::clamp((y + .034f) / .150f, 0.f, 1.f));
            const int n = std::max(9, int(2 * kPi * r[3] / .0050f));
            const float turn = uni(rng) * 6.28f, len = mix(.0230f, .0092f, std::pow(x, .7f));
            for (int i = 0; i < n; ++i) {
                const float a = turn + 2 * kPi * (float(i) + .5f * uni(rng)) / float(n), c = std::cos(a), s = std::sin(a);
                const V3 d = unit({c * (.08f + .26f * uni(rng)), 1, s * (.08f + .26f * uni(rng)) + (x > .82f && s > 0 ? .5f : 0.f)});
                feather_.push_back({{side + r[0] + c * r[3], y, r[2] + s * r[3], Leg}, {d[0], d[1], d[2], len * (.7f + .7f * uni(rng))}, {c, .05f, s, mix(.0062f, .0030f, x) * (.75f + .5f * uni(rng))}, {uni(rng), uni(rng), .25f + .55f * uni(rng), .45f}});
            }
        }
    }
}

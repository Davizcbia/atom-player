#pragma once
#include <algorithm>
#include <cmath>

// Three numbers, and a turn: what Sculpt, Body and Dawn reckon with.
struct V { float x = 0, y = 0, z = 0; };
inline V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V operator*(V a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float len(V a) { return std::sqrt(dot(a, a)); }
inline V unit(V a) { return a * (1 / std::max(1e-9f, len(a))); }
inline V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float mix(float a, float b, float t) { return a + (b - a) * t; }
inline V mix(V a, V b, float t) { return a + (b - a) * t; }
inline float clamp1(float x) { return std::clamp(x, 0.f, 1.f); }
inline float ss(float a, float b, float x) { x = clamp1((x - a) / (b - a)); return x * x * (3 - 2 * x); }

struct Turn { float x = 0, y = 0, z = 0, w = 1; };
inline Turn operator*(Turn a, Turn b)
{
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
inline Turn back(Turn a) { return {-a.x, -a.y, -a.z, a.w}; }
inline V turned(Turn q, V v) { const V u{q.x, q.y, q.z}; const V t = cross(u, v) * 2; return v + t * q.w + cross(u, t); }
inline Turn about(V axis, float degrees) { const float a = degrees * .00872664626f; const V u = unit(axis) * std::sin(a); return {u.x, u.y, u.z, std::cos(a)}; }
inline Turn unit(Turn q) { const float l = 1 / std::max(1e-9f, std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w)); return {q.x * l, q.y * l, q.z * l, q.w * l}; }
inline Turn between(V a, V b) // the shortest turn from one way to another
{
    a = unit(a); b = unit(b); const float d = dot(a, b);
    if (d < -.99999f) return about(std::abs(a.x) < .8f ? cross(a, {1, 0, 0}) : cross(a, {0, 1, 0}), 180);
    const V c = cross(a, b); return unit(Turn{c.x, c.y, c.z, 1 + d});
}
inline Turn halfway(Turn a, Turn b, float t)
{
    if (a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0) b = {-b.x, -b.y, -b.z, -b.w};
    return unit(Turn{mix(a.x, b.x, t), mix(a.y, b.y, t), mix(a.z, b.z, t), mix(a.w, b.w, t)});
}
inline Turn frame(V along0, V side0, V along, V side) // the turn that takes one pair of ways to another (the sides only as far as they are square to the first)
{
    const Turn a = between(along0, along);
    const V l = unit(along), s = turned(a, side0), p = unit(s - l * dot(s, l)), q = unit(side - l * dot(side, l));
    const float c = std::clamp(dot(p, q), -1.f, 1.f), n = dot(cross(p, q), l);
    return about(l, std::atan2(n, c) * 57.2957795f) * a;
}

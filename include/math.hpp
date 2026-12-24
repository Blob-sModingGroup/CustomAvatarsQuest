#pragma once
// Maths en C++ pur (testables sur PC, sans dépendre des méthodes Unity).
#include <algorithm>
#include <cmath>

namespace ca {

struct V3 {
    float x = 0, y = 0, z = 0;
    V3 operator+(V3 o) const { return {x + o.x, y + o.y, z + o.z}; }
    V3 operator-(V3 o) const { return {x - o.x, y - o.y, z - o.z}; }
    V3 operator*(float s) const { return {x * s, y * s, z * s}; }
};
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float len(V3 a) { return std::sqrt(dot(a, a)); }
inline V3 norm(V3 a) {
    float l = len(a);
    return l > 1e-6f ? a * (1.0f / l) : V3{0, 0, 0};
}

struct Q {
    float x = 0, y = 0, z = 0, w = 1;
    Q operator*(Q b) const {
        return {w * b.x + x * b.w + y * b.z - z * b.y, w * b.y - x * b.z + y * b.w + z * b.x,
                w * b.z + x * b.y - y * b.x + z * b.w, w * b.w - x * b.x - y * b.y - z * b.z};
    }
    V3 operator*(V3 v) const {
        V3 q{x, y, z};
        V3 t = cross(q, v) * 2.0f;
        return v + t * w + cross(q, t);
    }
};
inline Q inverse(Q q) { return {-q.x, -q.y, -q.z, q.w}; }
inline Q normalize(Q q) {
    float l = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return {q.x / l, q.y / l, q.z / l, q.w / l};
}
inline Q angleY(float rad) { return {0, std::sin(rad / 2), 0, std::cos(rad / 2)}; }

// Rotation la plus courte qui amène la direction a sur la direction b.
inline Q fromTo(V3 a, V3 b) {
    a = norm(a);
    b = norm(b);
    float d = dot(a, b);
    if (d < -0.9999f) {
        V3 axis = cross({1, 0, 0}, a);
        if (len(axis) < 1e-3f) axis = cross({0, 1, 0}, a);
        axis = norm(axis);
        return {axis.x, axis.y, axis.z, 0};
    }
    V3 c = cross(a, b);
    return normalize({c.x, c.y, c.z, 1 + d});
}

struct TwoBone {
    V3 mid, end;
};

// IK analytique à deux os : nouvelles positions du coude/genou et de la main/du pied.
inline TwoBone solveTwoBone(V3 root, V3 mid, V3 end, V3 target, V3 pole) {
    float l1 = len(mid - root), l2 = len(end - mid);
    V3 to = target - root;
    float d = std::clamp(len(to), std::fabs(l1 - l2) + 1e-4f, std::max(l1 + l2 - 1e-4f, 2e-4f));
    V3 dir = norm(to);
    if (len(dir) < 0.5f) dir = {0, -1, 0};
    V3 side = pole - dir * dot(pole, dir);
    if (len(side) < 1e-4f) side = cross(dir, {1, 0, 0});
    side = norm(side);
    float c = l1 > 1e-6f ? std::clamp((l1 * l1 + d * d - l2 * l2) / (2 * l1 * d), -1.0f, 1.0f) : 1.0f;
    float s = std::sqrt(1 - c * c);
    return {root + (dir * c + side * s) * l1, root + dir * d};
}

}  // namespace ca

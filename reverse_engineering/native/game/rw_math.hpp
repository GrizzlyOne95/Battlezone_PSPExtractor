#pragma once

// The vector helpers the game's own code calls, in the order its vector unit
// adds, so both give the same bits.
#include "guest_types.hpp"

#include <cmath>

namespace bz {

struct Vec3 { float x, y, z; };
struct Matrix3 { Vec3 right, up, at; };
using Frame = Matrix; // RwMatrix

inline Vec3 xyz(const Vec4 &v) { return {v.x, v.y, v.z}; }

// 0x22330c: v.x * right + v.y * up + v.z * at.
inline Vec3 transform(const Matrix3 &m, const Vec3 &v) {
    const auto row = [&](float a, float b, float c) { return 0.0f + a * v.x + b * v.y + c * v.z; };
    return {row(m.right.x, m.up.x, m.at.x), row(m.right.y, m.up.y, m.at.y), row(m.right.z, m.up.z, m.at.z) + 0.0f};
}
// 0x223434
inline Matrix3 transposed(const Matrix3 &m) {
    return {{m.right.x, m.up.x, m.at.x}, {m.right.y, m.up.y, m.at.y}, {m.right.z, m.up.z, m.at.z}};
}
// 0x222f30
inline float dot(const Vec3 &a, const Vec3 &b) { return a.x * b.x + a.y * b.y + a.z * b.z + 0.0f; }
// 0x223080: a zero vector stays zero.
inline Vec3 normalized(const Vec3 &v) {
    const float square = dot(v, v);
    const float scale = square == 0.0f ? 0.0f : 1.0f / std::sqrt(square);
    return {v.x * scale, v.y * scale, v.z * scale};
}
// 0x223ea0
inline float square_root(float value) { return std::fabs(std::sqrt(value)); }

} // namespace bz

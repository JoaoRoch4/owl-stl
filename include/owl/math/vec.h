// SPDX-License-Identifier: BSD-3-Clause
// owl::math: the small types geometry is written in, with no Qt (the user,
// 2026-12-26: "cria uma classe de tipos, tipo vec3, vec2, arr2, arr3, model").
// vec2 and vec3 are points and directions, with their arithmetic; arr2 and
// arr3 are two or three of anything else, as a triangle's corners.
#ifndef OWL_MATH_VEC_H
#define OWL_MATH_VEC_H

#include <array>
#include <cmath>
#include <cstddef>

namespace owl::math {

template <typename T>
using arr2 = std::array<T, 2>;
template <typename T>
using arr3 = std::array<T, 3>;

struct vec2 {
  float x = 0;
  float y = 0;

  friend constexpr vec2 operator+(vec2 a, vec2 b) {
    return {a.x + b.x, a.y + b.y};
  }
  friend constexpr vec2 operator-(vec2 a, vec2 b) {
    return {a.x - b.x, a.y - b.y};
  }
  friend constexpr vec2 operator*(vec2 a, float by) {
    return {a.x * by, a.y * by};
  }
  friend constexpr vec2 operator*(float by, vec2 a) { return a * by; }
  friend constexpr bool operator==(vec2, vec2) = default;
};

struct vec3 {
  float x = 0;
  float y = 0;
  float z = 0;

  /** x, y and z by their place: 0, 1 and 2. */
  constexpr float& operator[](std::size_t axis) {
    return axis == 0 ? x : axis == 1 ? y : z;
  }
  constexpr float operator[](std::size_t axis) const {
    return axis == 0 ? x : axis == 1 ? y : z;
  }

  friend constexpr vec3 operator+(vec3 a, vec3 b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
  }
  friend constexpr vec3 operator-(vec3 a, vec3 b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
  }
  friend constexpr vec3 operator-(vec3 a) { return {-a.x, -a.y, -a.z}; }
  friend constexpr vec3 operator*(vec3 a, float by) {
    return {a.x * by, a.y * by, a.z * by};
  }
  friend constexpr vec3 operator*(float by, vec3 a) { return a * by; }
  friend constexpr vec3 operator/(vec3 a, float by) {
    return {a.x / by, a.y / by, a.z / by};
  }
  friend constexpr bool operator==(vec3, vec3) = default;
};

/** The product of their lengths and the cosine between them. */
[[nodiscard]] constexpr float dot(vec2 a, vec2 b) {
  return (a.x * b.x) + (a.y * b.y);
}
[[nodiscard]] constexpr float dot(vec3 a, vec3 b) {
  return (a.x * b.x) + (a.y * b.y) + (a.z * b.z);
}
/** Square to both, by the right hand: x cross y is z. */
[[nodiscard]] constexpr vec3 cross(vec3 a, vec3 b) {
  return {(a.y * b.z) - (a.z * b.y), (a.z * b.x) - (a.x * b.z),
          (a.x * b.y) - (a.y * b.x)};
}
/** The same of two in a plane: twice the area between them, signed. */
[[nodiscard]] constexpr float cross(vec2 a, vec2 b) {
  return (a.x * b.y) - (a.y * b.x);
}
[[nodiscard]] inline float length(vec3 a) { return std::sqrt(dot(a, a)); }
/** The same way, 1 long; nothing if a is nothing. */
[[nodiscard]] inline vec3 normalized(vec3 a) {
  const float long_ = length(a);
  return long_ > 0 ? a / long_ : vec3{};
}
/** The way a triangle faces: its corners go counterclockwise around it. */
[[nodiscard]] inline vec3 normalOf(const arr3<vec3>& corners) {
  return normalized(cross(corners[1] - corners[0], corners[2] - corners[0]));
}

static_assert(cross(vec3{1, 0, 0}, vec3{0, 1, 0}) == vec3{0, 0, 1});
static_assert(vec3{1, 2, 3}[2] == 3 && dot(vec3{1, 2, 3}, vec3{2, 1, 1}) == 7);

}  // namespace owl::math

#endif  // OWL_MATH_VEC_H

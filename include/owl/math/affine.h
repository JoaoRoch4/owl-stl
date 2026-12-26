// SPDX-License-Identifier: BSD-3-Clause
// owl::math::affine: a thing's place, turn and size, in one.
#ifndef OWL_MATH_AFFINE_H
#define OWL_MATH_AFFINE_H

#include "owl/math/vec.h"

namespace owl::math {

/** Where a point of one space is in another: its three axes there, as long as
 * it is scaled, and its middle. The one made of nothing changes nothing. */
struct affine {
  vec3 x{1, 0, 0};
  vec3 y{0, 1, 0};
  vec3 z{0, 0, 1};
  vec3 at{};

  /** A way, which has no place. */
  [[nodiscard]] constexpr vec3 way(vec3 v) const {
    return (x * v.x) + (y * v.y) + (z * v.z);
  }
  [[nodiscard]] constexpr vec3 point(vec3 v) const { return way(v) + at; }
  /** The way a surface faces: it stays square to the surface however that is
   * stretched. Not 1 long. */
  [[nodiscard]] constexpr vec3 normal(vec3 v) const {
    const vec3 made =
        (cross(y, z) * v.x) + (cross(z, x) * v.y) + (cross(x, y) * v.z);
    return mirrors() ? -made : made;
  }
  /** How many times larger what is in it gets; negative if mirrors(). */
  [[nodiscard]] constexpr float volume() const { return dot(cross(x, y), z); }
  /** Whether a triangle that went counterclockwise goes the other way. */
  [[nodiscard]] constexpr bool mirrors() const { return volume() < 0; }

  /** b's space first, and then a's. */
  friend constexpr affine operator*(const affine& a, const affine& b) {
    return {
        .x = a.way(b.x), .y = a.way(b.y), .z = a.way(b.z), .at = a.point(b.at)};
  }
  friend constexpr bool operator==(const affine&, const affine&) = default;
};

static_assert(affine{}.point({1, 2, 3}) == vec3{1, 2, 3});
static_assert((affine{.at = {1, 0, 0}} * affine{.x = {2, 0, 0}})
                  .point({1, 0, 0}) == vec3{3, 0, 0});
static_assert(affine{.x = {-1, 0, 0}}.mirrors() &&
              affine{.x = {-1, 0, 0}}.normal({0, 1, 0}) == vec3{0, 1, 0});

}  // namespace owl::math

#endif  // OWL_MATH_AFFINE_H

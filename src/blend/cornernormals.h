// SPDX-License-Identifier: BSD-3-Clause
// owl::blend, inside: which way each corner of a mesh faces.
#ifndef OWL_BLEND_CORNERNORMALS_H
#define OWL_BLEND_CORNERNORMALS_H

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "owl/math/vec.h"

namespace owl::blend::detail {

/** What the normals are worked out of. Every number is of something it has. */
struct Shape {
  std::span<const math::vec3> points;
  std::span<const int> corners; /**< Each one's point. */
  std::span<const int> starts;  /**< Each face's first corner, and the end. */
  std::span<const std::array<int, 2>> edges;
  const std::vector<bool>& flat;  /**< Each face; empty: none is. */
  const std::vector<bool>& sharp; /**< Each edge; empty: none is. */
};

[[nodiscard]] std::vector<math::vec3> faceNormals(const Shape& shape);

/**
 * A corner's normal: its face's, or that of all the faces around its point up
 * to an edge that is sharp, or as sharp as angle. turned: how far from that
 * someone turned it, as Blender keeps it; none, or one a corner.
 */
[[nodiscard]] std::vector<math::vec3> cornerNormals(
    const Shape& shape, std::span<const math::vec3> faces,
    std::optional<float> angle,
    std::span<const std::array<std::int16_t, 2>> turned);

}  // namespace owl::blend::detail

#endif  // OWL_BLEND_CORNERNORMALS_H

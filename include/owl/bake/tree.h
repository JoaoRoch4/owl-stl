// SPDX-License-Identifier: BSD-3-Clause
// owl::bake: triangles found fast, for what is baked out of a mesh.
#ifndef OWL_BAKE_TREE_H
#define OWL_BAKE_TREE_H

#include <cstdint>
#include <optional>
#include <vector>

#include "owl/bake/gltf.h"
#include "owl/math/vec.h"

namespace owl::bake {

using Triangle = arr3<vec3>;

/** Where a ray meets a triangle. */
struct Hit {
  float far = 0;
  bool back = false; /**< It meets the triangle's back: the ray was inside. */
};
/** None if it meets none. */
using TreeHit = std::optional<Hit>;

/**
 * Triangles in a tree of boxes: the nearest one to a point, and the first one
 * a ray meets, without a look at all of them. Any number of threads may ask.
 */
class Tree {
 public:
  explicit Tree(std::vector<Triangle> triangles);

  /** How far at is from the nearest triangle. */
  [[nodiscard]] float distance(vec3 at) const;

  /** The first triangle on the way from there, no further than most. */
  [[nodiscard]] TreeHit first(vec3 from, vec3 way, float most) const;

 private:
  struct Node {
    vec3 low;
    vec3 high;
    /** A leaf's first triangle, or a branch's second child: the first one is
     * the next node. */
    std::uint32_t start = 0;
    std::uint32_t count = 0; /**< A leaf's triangles; 0 for a branch. */
  };
  void split(std::uint32_t start, std::uint32_t count);

  std::vector<Triangle> triangles_;
  std::vector<Node> nodes_;
};

/** mesh's solid triangles. */
[[nodiscard]] std::vector<Triangle> trianglesOf(const Mesh& mesh);

}  // namespace owl::bake

#endif  // OWL_BAKE_TREE_H

// SPDX-License-Identifier: BSD-3-Clause
// owl::model: triangles found fast, for what is worked out of a mesh: what
// things land on, and (owl::bake) its light.
#ifndef OWL_MODEL_TREE_H
#define OWL_MODEL_TREE_H

#include <cstdint>
#include <optional>
#include <vector>

#include "owl/math/vec.h"
#include "owl/model/solid.h"

namespace owl::model {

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

/** count ways all over the sphere, evenly. */
[[nodiscard]] std::vector<vec3> waysAround(int count);

/** How finely distancesOf() works. */
struct Fineness {
  float cell = 0;     /**< A point every so much. */
  float margin = 0;   /**< So far around the mesh. */
  float furthest = 0; /**< No distance is over it. */
  int ways = 32;      /**< Looked, from each point, to tell in from out. */
};
/** The distances around triangles that go to half on each side of the middle.
 * On every core. */
[[nodiscard]] Solid::Grid distancesOf(const Tree& tree, vec3 half,
                                      const Fineness& fineness);

}  // namespace owl::model

#endif  // OWL_MODEL_TREE_H

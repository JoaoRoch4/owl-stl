// SPDX-License-Identifier: BSD-3-Clause
// owl::bake: what is worked out of a mesh once, on a computer: its ambient
// occlusion, and the distances things land on it by.
#ifndef OWL_BAKE_BAKE_H
#define OWL_BAKE_BAKE_H

#include <vector>

#include "owl/bake/gltf.h"
#include "owl/bake/tree.h"
#include "owl/model/solid.h"

namespace owl::bake {

/**
 * How much of the place around it each texel of a side x side picture sees,
 * 0 to 1, rows from the top: 1 where nothing within reach is in the way. The
 * texels no triangle covers take their neighbors', for the smaller levels.
 */
[[nodiscard]] std::vector<float> occlusionOf(const Mesh& mesh, const Tree& tree,
                                             int side, float reach);

/** A material's heights: a square picture of them, 0 to 1, that repeats. */
struct Relief {
  std::vector<float> heights;
  int side = 0;
  float deep = 0; /**< From 0 to 1, of the picture's side. */
};

/** How much of the place each of its texels sees: the cracks are darker. */
[[nodiscard]] std::vector<float> occlusionOf(const Relief& relief);

/** The distances around a mesh that goes to half on each side of the middle:
 * a point every cell, up to margin away; none is over furthest. */
[[nodiscard]] model::Solid::Grid distancesOf(const Tree& tree, vec3 half,
                                             float cell, float margin,
                                             float furthest);

}  // namespace owl::bake

#endif  // OWL_BAKE_BAKE_H

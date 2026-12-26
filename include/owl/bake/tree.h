// SPDX-License-Identifier: BSD-3-Clause
// owl::bake: a glTF's triangles, for owl::model's Tree.
#ifndef OWL_BAKE_TREE_H
#define OWL_BAKE_TREE_H

#include <vector>

#include "owl/bake/gltf.h"
#include "owl/model/tree.h"

namespace owl::bake {

using model::Hit;
using model::Tree;
using model::Triangle;

/** mesh's solid triangles. */
[[nodiscard]] std::vector<Triangle> trianglesOf(const Mesh& mesh);

}  // namespace owl::bake

#endif  // OWL_BAKE_TREE_H

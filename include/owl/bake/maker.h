// SPDX-License-Identifier: BSD-3-Clause
// owl::bake: a glTF made what an app carries. owl-assets (tools/assets) is
// these on the command line.
#ifndef OWL_BAKE_MAKER_H
#define OWL_BAKE_MAKER_H

#include <filesystem>

#include "owl/bake/files.h"
#include "owl/model/model.h"

namespace owl::bake {

/** A material's pictures, or why they couldn't be made. */
using PicturesResult = model::Result<model::Pictures>;

/**
 * The one mesh of a glTF as a Model: in the middle of the world, longest units
 * long, its ambient occlusion baked and its pictures made textures. What its
 * material says is see-through (alphaMode BLEND) comes last. Takes minutes,
 * on every core.
 */
[[nodiscard]] model::ModelResult makeModel(const std::filesystem::path& gltf,
                                           float longest = 3.2F);

/**
 * The first material of a glTF, for a wall of no metal: its textures, with the
 * height of heights (a square picture, black the deepest) where the metalness
 * would be. deep is how far down that is, of the picture's side.
 */
[[nodiscard]] PicturesResult makeMaterial(const std::filesystem::path& gltf,
                                          const std::filesystem::path& heights,
                                          float deep);

}  // namespace owl::bake

#endif  // OWL_BAKE_MAKER_H

// SPDX-License-Identifier: BSD-3-Clause
// owl::bake: a glTF made what an app carries. owl-assets (tools/assets) is
// these on the command line.
#ifndef OWL_BAKE_MAKER_H
#define OWL_BAKE_MAKER_H

#include <cstdint>
#include <filesystem>

#include "owl/bake/files.h"
#include "owl/model/fromblend.h"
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

/** A .blend as a Scene, and what of it couldn't be. */
using BlendResult = model::Result<model::BlendMade>;

/**
 * All of a .blend, as it was left: its things in their places, and each picture
 * a texture in ASTC 8x8, no larger than side. A picture that isn't in the
 * .blend is read from beside it; an EXR of the same name comes first. What it
 * lacks is said, not refused.
 */
[[nodiscard]] BlendResult makeScene(const std::filesystem::path& blend,
                                    std::uint32_t side = 2048);
/** The same with no picture: only what it would have, at once. */
[[nodiscard]] BlendResult outlineOf(const std::filesystem::path& blend);

/**
 * The first material of a glTF, for a wall of no metal: its textures, with the
 * height of heights (a square picture, black the deepest) where the metalness
 * would be. deep is how far down that is, of the picture's side.
 */
[[nodiscard]] PicturesResult makeMaterial(const std::filesystem::path& gltf,
                                          const std::filesystem::path& heights,
                                          float deep);
/** The same of the first material of a .blend that has a picture of its color,
 * with the heights of what displaces it. No picture is larger than 2048. */
[[nodiscard]] PicturesResult makeMaterial(const std::filesystem::path& blend,
                                          float deep);

}  // namespace owl::bake

#endif  // OWL_BAKE_MAKER_H

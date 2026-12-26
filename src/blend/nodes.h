// SPDX-License-Identifier: BSD-3-Clause
// owl::blend, inside: what a tree of shader nodes comes down to.
#ifndef OWL_BLEND_NODES_H
#define OWL_BLEND_NODES_H

#include <functional>
#include <optional>
#include <string_view>
#include <vector>

#include "owl/blend/blendfile.h"
#include "owl/blend/blendscene.h"

namespace owl::blend::detail {

/** The place of a file's image in the scene's pictures. */
using PictureOf = std::function<std::size_t(const BlendStruct& image)>;

/** Whether an image is in the screen's curve, and not only numbers. */
[[nodiscard]] bool isColor(const BlendStruct& image);
/** An "MA" of the file's: what it tells the Principled BSDF, or the nearest to
 * it that its nodes say. */
[[nodiscard]] Material readMaterial(const BlendStruct& material,
                                    const PictureOf& picture);
/** A "WO". */
[[nodiscard]] World readWorld(const BlendStruct& world,
                              const PictureOf& picture);

}  // namespace owl::blend::detail

#endif  // OWL_BLEND_NODES_H

// SPDX-License-Identifier: BSD-3-Clause
// owl::model: a Scene out of Blender's file (owl::blend). An app opens a .blend
// with it as it is; owl::bake packs the pictures for one that carries them.
#ifndef OWL_MODEL_FROMBLEND_H
#define OWL_MODEL_FROMBLEND_H

#include <functional>
#include <string>
#include <vector>

#include "owl/blend/blendscene.h"
#include "owl/model/scene.h"

namespace owl::model {

/** The pixels of an image of a .blend, or why there are none. */
using PixelsResult = Result<Pixels>;
/** A texture, or why it couldn't be made. */
using TextureResult = Result<Texture>;

/** What is the caller's: where a picture's file is and what decodes it, and
 * how its pixels are kept. */
struct PictureTools {
  std::function<PixelsResult(const blend::Picture& picture)> read;
  /** Of pixels, for the GPU; without it, they are kept as they are. */
  std::function<TextureResult(Pixels pixels)> keep{};
};

/** A scene, and what it lacks: what BlendScene missed, and the pictures that
 * couldn't be read, each in words. Without them it is of its plain colors. */
struct BlendMade {
  Scene scene;
  std::vector<std::string> lacks;
};

/** Every picture is read once, and only those that some skin shows. */
[[nodiscard]] BlendMade sceneOf(const blend::BlendScene& from,
                                const PictureTools& pictures);

}  // namespace owl::model

#endif  // OWL_MODEL_FROMBLEND_H

// SPDX-License-Identifier: BSD-3-Clause

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "blendfiles.h"
#include "owl/bake/maker.h"
#include "owl/bake/pictures.h"
#include "owl/blend/blendscene.h"
#include "owl/image/image.h"
#include "owl/model/fromblend.h"
#include "owl/model/scene.h"
#include "owl/texture/texture.h"

namespace owl::bake {

namespace {

using model::BlendMade;
using model::Pixels;
using model::Texture;
using model::TextureResult;

/** owl::image's are multiplied by their alpha: a cut out leaf's edge would be
 * dark. */
Pixels straight(const owl::image::Pixels& from) {
  Pixels made{.width = static_cast<std::uint32_t>(from.size.width),
              .height = static_cast<std::uint32_t>(from.size.height),
              .rgba = {}};
  made.rgba.reserve(std::size_t{made.width} * made.height * 4);
  for (int y = 0; y < from.size.height; ++y) {
    const std::byte* const row = from.row(y);
    for (std::size_t x = 0; x < made.width; ++x) {
      const std::byte* const texel = row + (x * 4);
      const int alpha = std::to_integer<int>(texel[3]);
      for (std::size_t channel = 0; channel < 3; ++channel) {
        const int code = std::to_integer<int>(texel[channel]);
        made.rgba.push_back(static_cast<std::byte>(
            alpha == 0 ? code
                       : std::min(255, ((code * 255) + (alpha / 2)) / alpha)));
      }
      made.rgba.push_back(texel[3]);
    }
  }
  return made;
}

/** In ASTC 8x8, no larger than side. */
TextureResult packed(const Pixels& from, std::uint32_t side) {
  auto pixels =
      owl::image::Pixels::make({.width = static_cast<int>(from.width),
                                .height = static_cast<int>(from.height)});
  std::ranges::copy(from.rgba, pixels.data.get());
  return textureOf(noLarger(std::move(pixels), static_cast<int>(side)))
      .transform(
          [](model::Bytes ktx2) { return Texture{.bytes = std::move(ktx2)}; });
}

}  // namespace

BlendResult makeScene(const std::filesystem::path& blend, std::uint32_t side) {
  if (side == 0) {
    return std::unexpected(
        model::Error{.message = "a texture is larger than nothing"});
  }
  return openBlend(blend).transform([&](const blend::BlendScene& from) {
    BlendMade made = model::sceneOf(
        from,
        {.read =
             [&](const blend::Picture& picture) {
               return fileOf(picture, blend)
                   .and_then([](const model::Bytes& file) {
                     return readPicture(file);
                   })
                   .transform(&straight);
             },
         .keep = [&](const Pixels& pixels) { return packed(pixels, side); }});
    made.scene.solid = model::solidOf(made.scene);
    return made;
  });
}

BlendResult outlineOf(const std::filesystem::path& blend) {
  return openBlend(blend).transform([](const blend::BlendScene& from) {
    return model::sceneOf(
        from,
        {.read = [](const blend::Picture& /*picture*/) -> model::PixelsResult {
           return Pixels{.width = 1,
                         .height = 1,
                         .rgba = model::Bytes(4, std::byte{255})};
         },
         .keep = [](const Pixels& /*pixels*/) -> TextureResult {
           return Texture{};
         }});
  });
}

}  // namespace owl::bake

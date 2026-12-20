// SPDX-License-Identifier: BSD-3-Clause
// owl::decode: a KTX2 file transcoded, any other picture through owl::image.
#include "owl/texture/decode.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "levels.h"
#include "owl/image/decoder.h"
#include "owl/image/image.h"
#include "owl/image/orientation.h"

namespace owl {

namespace {

// The size shown at side (its longer side; 0 or past it, the whole picture),
// rounded to the nearest pixel, never 0.
image::Size fitted(image::Size shown, std::uint32_t side) {
  const int longer = std::max(shown.width, shown.height);
  if (side == 0 || static_cast<int>(side) >= longer) return shown;
  const auto scaled = [longer, side](int length) {
    return std::max(1, (length * static_cast<int>(side) + longer / 2) / longer);
  };
  return {scaled(shown.width), scaled(shown.height)};
}

}  // namespace

texture::KtxTexResult decode(std::span<const std::byte> file, std::uint32_t side,
                             GlCompression compression) {
  if (texture::KtxImg::looksLike(file)) {
    auto ktx = texture::KtxImg::read({file.begin(), file.end()});
    if (!ktx) return std::unexpected{std::move(ktx.error())};
    return ktx->transcode(compression.format(), side);
  }

  auto decoder = image::open(file);
  if (!decoder) {
    return std::unexpected{texture::Error{.kind = texture::ErrorKind::kPicture,
                                          .message = std::move(decoder.error().message)}};
  }
  const image::Size stored = (*decoder)->size();
  const image::Orientation orientation = (*decoder)->orientation();
  const image::Size shown = fitted(image::shown(stored, orientation), side);
  // The stored picture is read at the size that turns into shown: its axes
  // swapped when the orientation turns it a quarter.
  const bool quarter = image::shown({1, 2}, orientation).width == 2;
  const image::Size out = quarter ? image::Size{shown.height, shown.width} : shown;
  auto read = (*decoder)->read({0, 0, stored.width, stored.height}, out);
  if (!read) {
    return std::unexpected{texture::Error{.kind = texture::ErrorKind::kPicture,
                                          .message = std::move(read.error().message)}};
  }
  image::Pixels level = image::turned(std::move(*read), orientation);

  std::vector<texture::Level> made;
  while (true) {
    made.push_back(texture::Level{.width = static_cast<std::uint32_t>(level.size.width),
                                  .height = static_cast<std::uint32_t>(level.size.height),
                                  .bytes = texture::levels::packed(level)});
    if (level.size.width == 1 && level.size.height == 1) break;
    level = texture::levels::next(level);
  }
  return texture::KtxTex{texture::Gpu::kRgba8, std::move(made)};
}

}  // namespace owl

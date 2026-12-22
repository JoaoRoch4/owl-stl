// SPDX-License-Identifier: BSD-3-Clause
// owl::texture, inside: the mip pyramid's sizes and pixels, shared by the
// encoder and by decode().
#ifndef OWL_TEXTURE_LEVELS_H
#define OWL_TEXTURE_LEVELS_H

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include "owl/image/image.h"
#include "owl/image/scale.h"

namespace owl::texture::levels {

/** The next level's side: half, rounded down, at least 1 (GL's rule). */
constexpr std::uint32_t half(std::uint32_t side) {
  return side > 1 ? side / 2 : 1;
}

/** How many levels a picture has down to 1x1. */
constexpr std::uint32_t count(std::uint32_t width, std::uint32_t height) {
  return static_cast<std::uint32_t>(std::bit_width(std::max(width, height)));
}
static_assert(count(333, 77) == 9 && count(1, 1) == 1 && count(640, 480) == 10);

/** The level after pixels: averaged down to half its size. */
inline owl::image::Pixels next(const owl::image::Pixels& pixels) {
  return owl::image::downscale(
      pixels,
      {static_cast<int>(half(static_cast<std::uint32_t>(pixels.size.width))),
       static_cast<int>(half(static_cast<std::uint32_t>(pixels.size.height)))});
}

/** pixels' rows packed one after the other (stride = width * 4). */
inline std::vector<std::byte> packed(const owl::image::Pixels& pixels) {
  const auto row = static_cast<std::size_t>(pixels.size.width) * 4;
  std::vector<std::byte> out(row *
                             static_cast<std::size_t>(pixels.size.height));
  for (int y = 0; y < pixels.size.height; ++y) {
    std::memcpy(out.data() + static_cast<std::size_t>(y) * row, pixels.row(y),
                row);
  }
  return out;
}

}  // namespace owl::texture::levels

#endif  // OWL_TEXTURE_LEVELS_H

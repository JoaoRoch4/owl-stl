// SPDX-License-Identifier: BSD-3-Clause
// owl::image: which animation decoder a file gets.

#include "owl/image/animation.h"

#include <array>
#include <cstddef>
#include <expected>
#include <memory>
#include <span>

#include "formats.h"

namespace owl::image {
namespace {

// A format that can hold an animation: how its files start, whether this one
// has more than one frame (without decoding pixels), and its frames.
struct Animated {
  bool (*matches)(std::span<const std::byte>);
  bool (*many)(std::span<const std::byte>);
  std::expected<std::unique_ptr<Animation>, Error> (*open)(
      std::span<const std::byte>);
};

// None, in an app that leaves the three out (OWL_IMAGE_*, CMakeLists.txt).
constexpr std::array<Animated, OWL_IMAGE_GIF + OWL_IMAGE_WEBP + OWL_IMAGE_AVIF>
    kAnimated{{
#if OWL_IMAGE_GIF
        {isGif, gifAnimated, openGifAnimation},
#endif
#if OWL_IMAGE_WEBP
        {isWebp, webpAnimated, openWebpAnimation},
#endif
#if OWL_IMAGE_AVIF
        {isAvif, avifAnimated, openAvifAnimation},
#endif
    }};

const Animated* formatOf(std::span<const std::byte> file) {
  for (const Animated& format : kAnimated) {
    if (format.matches(file)) return &format;
  }
  return nullptr;
}

}  // namespace

std::expected<std::unique_ptr<Animation>, Error> openAnimation(
    std::span<const std::byte> file) {
  const Animated* format = formatOf(file);
  // A still picture, or a format with no frames: open() reads it.
  if (format == nullptr || !format->many(file)) {
    return std::unexpected(Error{ErrorKind::kUnsupported, "not an animation"});
  }
  return format->open(file);
}

bool animated(std::span<const std::byte> file) {
  const Animated* format = formatOf(file);
  return format != nullptr && format->many(file);
}

}  // namespace owl::image

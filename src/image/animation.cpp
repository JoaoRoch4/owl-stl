// SPDX-License-Identifier: BSD-3-Clause
// owl::image: which animation decoder a file gets.

#include "owl/image/animation.h"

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

constexpr Animated kAnimated[] = {
    {isGif, gifAnimated, openGifAnimation},
    {isWebp, webpAnimated, openWebpAnimation},
    {isAvif, avifAnimated, openAvifAnimation},
};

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
    return std::unexpected(
        Error{ErrorKind::kUnsupported, "not an animation"});
  }
  return format->open(file);
}

bool animated(std::span<const std::byte> file) {
  const Animated* format = formatOf(file);
  return format != nullptr && format->many(file);
}

}  // namespace owl::image

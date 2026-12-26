// SPDX-License-Identifier: BSD-3-Clause
// owl::image: picking the decoder by the file's first bytes.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <span>
#include <string_view>

#include "formats.h"
#include "owl/image/decoder.h"
#include "owl/image/image.h"
#include "owl/image/scale.h"

namespace owl::image {
namespace {

// A format: how its files start, and its decoder.
struct Format {
  bool (*matches)(std::span<const std::byte>);
  std::expected<std::unique_ptr<Decoder>, Error> (*open)(
      std::span<const std::byte>);
};

// In the order they are tried: RAW last, since it also takes a plain TIFF.
// The app may leave any but the first two out (OWL_IMAGE_*, CMakeLists.txt).
constexpr Format kFormats[] = {
    {isJpeg, openJpeg},  {isPng, openPng},
#if OWL_IMAGE_WEBP
    {isWebp, openWebp},
#endif
#if OWL_IMAGE_AVIF
    {isAvif, openAvif},
#endif
#if OWL_IMAGE_JXL
    {isJxl, openJxl},
#endif
#if OWL_IMAGE_GIF
    {isGif, openGif},
#endif
#if OWL_IMAGE_SVG
    {isSvg, openSvg},
#endif
#if OWL_IMAGE_RAW
    {maybeRaw, openRaw},
#endif
};

}  // namespace

Rect clip(Rect region, Size size) {
  const int x0 = std::max(region.x, 0);
  const int y0 = std::max(region.y, 0);
  const int x1 = std::min(region.x + region.width, size.width);
  const int y1 = std::min(region.y + region.height, size.height);
  if (x1 <= x0 || y1 <= y0) return {};
  return {x0, y0, x1 - x0, y1 - y0};
}

void premultiply(std::byte* pixels, int width) {
  for (int x = 0; x < width; ++x) {
    std::byte* p = pixels + static_cast<std::size_t>(x) * 4;
    const auto alpha = std::to_integer<std::uint32_t>(p[3]);
    if (alpha == 255) continue;
    for (int c = 0; c < 3; ++c) {
      const auto value = std::to_integer<std::uint32_t>(p[c]);
      p[c] = static_cast<std::byte>((value * alpha + 127) / 255);
    }
  }
}

Pixels cutOut(const Pixels& frame, Rect region, Size out) {
  RowScaler scaler(region.size(), out);
  for (int y = region.y; y < region.y + region.height; ++y) {
    scaler.push(frame.row(y) + static_cast<std::size_t>(region.x) * 4);
  }
  return scaler.take();
}

bool startsWith(std::span<const std::byte> file, std::string_view bytes,
                std::size_t at) {
  if (file.size() < at + bytes.size()) return false;
  for (std::size_t i = 0; i < bytes.size(); ++i) {
    if (file[at + i] != static_cast<std::byte>(bytes[i])) return false;
  }
  return true;
}

Error emptyRead() {
  return {ErrorKind::kUnsupported, "empty region or output"};
}

std::expected<std::unique_ptr<Decoder>, Error> open(
    std::span<const std::byte> file) {
  for (const Format& format : kFormats) {
    if (format.matches(file)) return format.open(file);
  }
  return std::unexpected(
      Error{ErrorKind::kUnknownFormat, "no decoder knows this file"});
}

}  // namespace owl::image

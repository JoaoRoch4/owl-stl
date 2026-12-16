// SPDX-License-Identifier: BSD-3-Clause
// owl::image: turning stored pixels to be shown, by the EXIF orientation.
#include "owl/image/orientation.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <utility>

#include "owl/image/image.h"

namespace owl::image {
namespace {

struct Point {
  int x = 0;
  int y = 0;
};

// The stored pixel (in a picture of size stored) that shown pixel (u, v)
// comes from.
Point source(Orientation orientation, int u, int v, Size stored) {
  const int w = stored.width;
  const int h = stored.height;
  switch (orientation) {
    case Orientation::kNormal:
      return {u, v};
    case Orientation::kMirror:
      return {w - 1 - u, v};
    case Orientation::kRotate180:
      return {w - 1 - u, h - 1 - v};
    case Orientation::kFlip:
      return {u, h - 1 - v};
    case Orientation::kTranspose:
      return {v, u};
    case Orientation::kRotate90:
      return {v, h - 1 - u};
    case Orientation::kTransverse:
      return {w - 1 - v, h - 1 - u};
    case Orientation::kRotate270:
      return {w - 1 - v, u};
  }
  return {u, v};
}

// Little- or big-endian reads from a TIFF block.
std::uint32_t readTiff(std::span<const std::byte> tiff, std::size_t at,
                       int bytes, bool little) {
  std::uint32_t value = 0;
  for (int i = 0; i < bytes; ++i) {
    const auto byte = std::to_integer<std::uint32_t>(
        tiff[at + static_cast<std::size_t>(little ? bytes - 1 - i : i)]);
    value = (value << 8) | byte;
  }
  return value;
}

}  // namespace

bool sideways(Orientation orientation) {
  return orientation == Orientation::kTranspose ||
         orientation == Orientation::kRotate90 ||
         orientation == Orientation::kTransverse ||
         orientation == Orientation::kRotate270;
}

Size shown(Size stored, Orientation orientation) {
  if (sideways(orientation)) return {stored.height, stored.width};
  return stored;
}

Rect stored(Rect shown, Orientation orientation, Size stored) {
  if (shown.empty()) return {};
  // The maps are axis-aligned: two opposite corners give the rectangle.
  const Point a = source(orientation, shown.x, shown.y, stored);
  const Point b = source(orientation, shown.x + shown.width - 1,
                         shown.y + shown.height - 1, stored);
  const int left = std::min(a.x, b.x);
  const int top = std::min(a.y, b.y);
  return {left, top, std::max(a.x, b.x) - left + 1,
          std::max(a.y, b.y) - top + 1};
}

Pixels turned(Pixels pixels, Orientation orientation) {
  if (orientation == Orientation::kNormal || pixels.empty()) return pixels;
  Pixels out = Pixels::make(shown(pixels.size, orientation));
  for (int v = 0; v < out.size.height; ++v) {
    std::byte* row = out.row(v);
    for (int u = 0; u < out.size.width; ++u) {
      const Point from = source(orientation, u, v, pixels.size);
      std::memcpy(row + static_cast<std::size_t>(u) * 4,
                  pixels.row(from.y) + static_cast<std::size_t>(from.x) * 4, 4);
    }
  }
  return out;
}

Orientation exifOrientation(std::span<const std::byte> tiff) {
  if (tiff.size() < 8) return Orientation::kNormal;
  const auto first = std::to_integer<char>(tiff[0]);
  const bool little = first == 'I';
  if (!little && first != 'M') return Orientation::kNormal;
  if (readTiff(tiff, 2, 2, little) != 42) return Orientation::kNormal;
  const std::size_t ifd = readTiff(tiff, 4, 4, little);
  if (ifd + 2 > tiff.size()) return Orientation::kNormal;
  const std::size_t count = readTiff(tiff, ifd, 2, little);
  for (std::size_t i = 0; i < count; ++i) {
    const std::size_t entry = ifd + 2 + i * 12;
    if (entry + 12 > tiff.size()) break;
    if (readTiff(tiff, entry, 2, little) != 0x0112) continue;
    // A SHORT, left-justified in the entry's 4-byte value.
    const std::uint32_t value = readTiff(tiff, entry + 8, 2, little);
    if (value >= 1 && value <= 8) {
      return static_cast<Orientation>(value);
    }
    break;
  }
  return Orientation::kNormal;
}

}  // namespace owl::image

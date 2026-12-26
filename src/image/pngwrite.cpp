// SPDX-License-Identifier: BSD-3-Clause
// owl::image: a PNG written by libpng's simplified API, which hands errors
// back instead of jumping (png.cpp has the reader).
#include <png.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <utility>
#include <vector>

#include "owl/image/image.h"
#include "owl/image/write.h"

namespace owl::image {
namespace {

/** A color of a pixel alpha opaque, without the alpha it was multiplied by. */
constexpr std::byte straight(std::byte color, std::byte alpha) {
  const int a = std::to_integer<int>(alpha);
  if (a == 0) return std::byte{0};
  const int whole = ((std::to_integer<int>(color) * 255) + (a / 2)) / a;
  return static_cast<std::byte>(std::min(whole, 255));
}
static_assert(straight(std::byte{64}, std::byte{128}) == std::byte{128});
static_assert(straight(std::byte{200}, std::byte{255}) == std::byte{200});

/** Whether every pixel is. */
bool opaque(const Pixels& pixels) {
  for (int y = 0; y < pixels.size.height; ++y) {
    const std::byte* row = pixels.row(y);
    for (int x = 0; x < pixels.size.width; ++x) {
      if (row[(static_cast<std::size_t>(x) * 4) + 3] != std::byte{255}) {
        return false;
      }
    }
  }
  return true;
}

/** The rows one after the other: RGB, or RGBA with its alpha undone. */
std::vector<std::byte> packed(const Pixels& pixels, std::size_t channels) {
  std::vector<std::byte> out;
  out.reserve(static_cast<std::size_t>(pixels.size.width) *
              static_cast<std::size_t>(pixels.size.height) * channels);
  for (int y = 0; y < pixels.size.height; ++y) {
    const std::byte* row = pixels.row(y);
    for (int x = 0; x < pixels.size.width; ++x) {
      const std::byte* pixel = row + (static_cast<std::size_t>(x) * 4);
      for (std::size_t c = 0; c < 3; ++c) {
        out.push_back(straight(pixel[c], pixel[3]));
      }
      if (channels == 4) out.push_back(pixel[3]);
    }
  }
  return out;
}

}  // namespace

BytesResult toPng(const Pixels& pixels) {
  if (pixels.empty()) {
    return std::unexpected(
        Error{.kind = ErrorKind::kUnsupported, .message = "no pixels"});
  }
  const bool plain = opaque(pixels);
  const std::vector<std::byte> rows = packed(pixels, plain ? 3 : 4);
  png_image image{};
  image.version = PNG_IMAGE_VERSION;
  image.width = static_cast<png_uint_32>(pixels.size.width);
  image.height = static_cast<png_uint_32>(pixels.size.height);
  image.format = plain ? PNG_FORMAT_RGB : PNG_FORMAT_RGBA;
  const auto refused = [&image] {
    Error error{.kind = ErrorKind::kUnsupported,
                .message = std::string("libpng: ") + &image.message[0]};
    png_image_free(&image);
    return std::unexpected(std::move(error));
  };
  // Asked twice: how many bytes, then the bytes.
  png_alloc_size_t size = 0;
  if (png_image_write_to_memory(&image, nullptr, &size, 0, rows.data(), 0,
                                nullptr) == 0) {
    return refused();
  }
  std::vector<std::byte> file(size);
  if (png_image_write_to_memory(&image, file.data(), &size, 0, rows.data(), 0,
                                nullptr) == 0) {
    return refused();
  }
  file.resize(size);
  return file;
}

}  // namespace owl::image

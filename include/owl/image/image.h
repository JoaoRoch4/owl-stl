// SPDX-License-Identifier: BSD-3-Clause
// owl::image: pictures decoded by each format's own library, compiled with
// SIMD, with no Qt (the user, 2026-12-15: "o código que depende de lib png,
// lib jpeg, libxml, você deixa na STL", "não usa os decodificadores do Qt,
// usa os externos com SIMD de compilação"). The basic types.
#ifndef OWL_IMAGE_IMAGE_H
#define OWL_IMAGE_IMAGE_H

#include <cstddef>
#include <expected>
#include <memory>
#include <string>
#include <vector>

#include "owl/attributes.h"

namespace owl::image {

/** A width and a height, in pixels. */
struct Size {
  int width = 0;
  int height = 0;

  [[nodiscard]] bool empty() const { return width <= 0 || height <= 0; }
  friend bool operator==(const Size&, const Size&) = default;
};

/** A rectangle of pixels: its top left corner and its size. */
struct Rect {
  int x = 0;
  int y = 0;
  int width = 0;
  int height = 0;

  [[nodiscard]] Size size() const { return {width, height}; }
  [[nodiscard]] bool empty() const { return width <= 0 || height <= 0; }
  friend bool operator==(const Rect&, const Rect&) = default;
};

/**
 * Decoded pixels: RGBA, 8 bits a channel, premultiplied by alpha, rows of
 * stride bytes from the top.
 */
struct Pixels {
  Size size;
  std::size_t stride = 0;
  std::unique_ptr<std::byte[]> data;

  /** Room for size, rows packed (stride = width × 4); not cleared. */
  static Pixels make(Size size);

  [[nodiscard]] bool empty() const { return !data || size.empty(); }
  [[nodiscard]] std::byte* row(int y) OWL_LIFETIMEBOUND {
    return data.get() + static_cast<std::size_t>(y) * stride;
  }
  [[nodiscard]] const std::byte* row(int y) const OWL_LIFETIMEBOUND {
    return data.get() + static_cast<std::size_t>(y) * stride;
  }
};

/** Why a picture could not be read. */
enum class ErrorKind {
  kUnknownFormat, /**< No decoder knows these bytes. */
  kCorrupt,       /**< The format is known, the data broken. */
  kUnsupported,   /**< A valid file this decoder can't read. */
};

/** An error, and the library's own words for it. */
struct Error {
  ErrorKind kind = ErrorKind::kCorrupt;
  std::string message;
};

/** What can fail: a T, or the Error why not (owl::texture's name for it). */
template <typename T>
using Result = std::expected<T, Error>;
/** Decoded pixels, or why there are none. */
using PixelsResult = Result<Pixels>;
/** A file's bytes, or why it couldn't be made. */
using BytesResult = Result<std::vector<std::byte>>;

}  // namespace owl::image

#endif  // OWL_IMAGE_IMAGE_H

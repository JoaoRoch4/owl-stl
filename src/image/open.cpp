// SPDX-License-Identifier: BSD-3-Clause
// owl::image: picking the decoder by the file's first bytes.
#include <cstddef>
#include <expected>
#include <memory>
#include <span>

#include "formats.h"
#include "owl/image/decoder.h"
#include "owl/image/image.h"

namespace owl::image {
namespace {

// A format: how its files start, and its decoder.
struct Format {
  bool (*matches)(std::span<const std::byte>);
  std::expected<std::unique_ptr<Decoder>, Error> (*open)(
      std::span<const std::byte>);
};

constexpr Format kFormats[] = {
    {isJpeg, openJpeg},
};

}  // namespace

std::expected<std::unique_ptr<Decoder>, Error> open(
    std::span<const std::byte> file) {
  for (const Format& format : kFormats) {
    if (format.matches(file)) return format.open(file);
  }
  return std::unexpected(
      Error{ErrorKind::kUnknownFormat, "no decoder knows this file"});
}

}  // namespace owl::image

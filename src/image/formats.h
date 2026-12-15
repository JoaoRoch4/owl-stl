// SPDX-License-Identifier: BSD-3-Clause
// owl::image, inside: the decoder of each format, which open() picks by the
// file's first bytes.
#ifndef OWL_IMAGE_FORMATS_H
#define OWL_IMAGE_FORMATS_H

#include <cstddef>
#include <expected>
#include <memory>
#include <span>

#include "owl/image/decoder.h"
#include "owl/image/image.h"

namespace owl::image {

/** Whether file starts like a JPEG. */
[[nodiscard]] bool isJpeg(std::span<const std::byte> file);
/** A JPEG decoder on libjpeg-turbo. */
[[nodiscard]] std::expected<std::unique_ptr<Decoder>, Error> openJpeg(
    std::span<const std::byte> file);

}  // namespace owl::image

#endif  // OWL_IMAGE_FORMATS_H

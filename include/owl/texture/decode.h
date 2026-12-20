// SPDX-License-Identifier: BSD-3-Clause
// owl::decode: the one way in for a picture going to the GPU (the user,
// 2026-12-20: "cria ... owl::decode").
#ifndef OWL_TEXTURE_DECODE_H
#define OWL_TEXTURE_DECODE_H

#include <cstddef>
#include <cstdint>
#include <span>

#include "owl/texture/glcompression.h"
#include "owl/texture/texture.h"

namespace owl {

/**
 * file's levels for the GPU, the largest covering side (its longer side;
 * 0 for the whole picture), down to 1x1, never enlarged:
 * - a KTX2 file is transcoded to compression's format;
 * - any other picture owl::image reads (JPEG, PNG, WebP, AVIF, JXL, GIF,
 *   RAW, SVG) is decoded at that size, turned as its EXIF says, and given
 *   as RGBA8 with its pyramid: encoding ASTC on the spot would be too slow,
 *   so that is KtxImg::encode's work, in the background.
 */
[[nodiscard]] texture::KtxTexResult decode(std::span<const std::byte> file,
                                           std::uint32_t side,
                                           GlCompression compression);

}  // namespace owl

#endif  // OWL_TEXTURE_DECODE_H

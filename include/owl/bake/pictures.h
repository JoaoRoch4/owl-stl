// SPDX-License-Identifier: BSD-3-Clause
// owl::bake: pictures made textures, and back.
#ifndef OWL_BAKE_PICTURES_H
#define OWL_BAKE_PICTURES_H

#include <cstddef>
#include <span>

#include "owl/bake/files.h"
#include "owl/image/exr.h"
#include "owl/image/image.h"
#include "owl/model/model.h"

namespace owl::bake {

/** A picture's pixels, or why they couldn't be read. */
using PixelsResult = model::Result<owl::image::Pixels>;

/**
 * A picture's pixels: JPEG, PNG, EXR or another owl::image was built with.
 * values is what an EXR holds, which it doesn't say; the others are already in
 * 8 bits.
 */
[[nodiscard]] PixelsResult readPicture(
    std::span<const std::byte> file,
    owl::image::ExrValues values = owl::image::ExrValues::kNumbers);

/** pixels, or the first of their halves that is no larger than side. */
[[nodiscard]] owl::image::Pixels noLarger(owl::image::Pixels pixels, int side);

/**
 * pixels and their smaller levels as a KTX2 file in ASTC 8x8 (the user,
 * 2026-12-26: "Usa 8x8"): 2 bits a pixel, which the GPU keeps as they are. The
 * file has the first row on top, as the picture.
 */
[[nodiscard]] BytesResult textureOf(const owl::image::Pixels& pixels);
/**
 * An EXR file's pixels and their smaller levels as a KTX2 file in half floats,
 * for light brighter than white: 8 bytes a pixel on the GPU, 32 times
 * textureOf()'s.
 */
[[nodiscard]] BytesResult floatsOf(std::span<const std::byte> exr);

/**
 * A KTX2 file's largest level as a PNG file (the user, 2026-12-26: "Faz
 * descomprimir pra png"): what is left of the picture it was made from.
 */
[[nodiscard]] BytesResult pngOf(std::span<const std::byte> ktx2);
/** The same as an EXR file, with the same numbers; one of floatsOf()'s gives
 * its half floats back. */
[[nodiscard]] BytesResult exrOf(std::span<const std::byte> ktx2);

}  // namespace owl::bake

#endif  // OWL_BAKE_PICTURES_H

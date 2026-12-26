// SPDX-License-Identifier: BSD-3-Clause
// owl::image: pixels as a file again (the user, 2026-12-26: "Faz
// descomprimir pra png").
#ifndef OWL_IMAGE_WRITE_H
#define OWL_IMAGE_WRITE_H

#include "owl/image/image.h"

namespace owl::image {

/**
 * pixels as a PNG file, by libpng: RGB if every pixel is opaque, else RGBA.
 * Nothing is lost but the color under what is see-through, which premultiplied
 * pixels no longer have whole.
 */
[[nodiscard]] BytesResult toPng(const Pixels& pixels);

}  // namespace owl::image

#endif  // OWL_IMAGE_WRITE_H

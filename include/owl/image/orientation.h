// SPDX-License-Identifier: BSD-3-Clause
// owl::image: how a stored picture is turned to be shown, by its EXIF
// orientation.
#ifndef OWL_IMAGE_ORIENTATION_H
#define OWL_IMAGE_ORIENTATION_H

#include <cstddef>
#include <cstdint>
#include <span>

#include "owl/image/image.h"

namespace owl::image {

/** The EXIF orientation: how the stored pixels are turned to be shown. */
enum class Orientation : std::uint8_t {
  kNormal = 1,     /**< As stored. */
  kMirror = 2,     /**< Mirrored left to right. */
  kRotate180 = 3,  /**< Half a turn. */
  kFlip = 4,       /**< Mirrored top to bottom. */
  kTranspose = 5,  /**< Mirrored along the top-left diagonal. */
  kRotate90 = 6,   /**< A quarter turn clockwise. */
  kTransverse = 7, /**< Mirrored along the top-right diagonal. */
  kRotate270 = 8,  /**< A quarter turn counterclockwise. */
};

/** Whether the orientation swaps width and height. */
[[nodiscard]] bool sideways(Orientation orientation);

/** The size of the picture as shown. */
[[nodiscard]] Size shown(Size stored, Orientation orientation);

/** The rectangle of the stored picture (of size stored) that a rectangle of
 * the shown one comes from. */
[[nodiscard]] Rect stored(Rect shown, Orientation orientation, Size stored);

/** Pixels read as stored (a whole picture or a region of it), turned to be
 * shown. */
[[nodiscard]] Pixels turned(Pixels pixels, Orientation orientation);

/** The orientation in a TIFF/EXIF block (the bytes after "Exif\0\0"); kNormal
 * when it has none or is broken. */
[[nodiscard]] Orientation exifOrientation(std::span<const std::byte> tiff);

}  // namespace owl::image

#endif  // OWL_IMAGE_ORIENTATION_H

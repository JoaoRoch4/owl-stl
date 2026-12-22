// SPDX-License-Identifier: BSD-3-Clause
// owl::image, inside: the decoder of each format, which open() picks by the
// file's first bytes.
#ifndef OWL_IMAGE_FORMATS_H
#define OWL_IMAGE_FORMATS_H

#include <cstddef>
#include <expected>
#include <memory>
#include <span>
#include <string_view>

#include "owl/image/animation.h"
#include "owl/image/decoder.h"
#include "owl/image/image.h"

namespace owl::image {

/** region clipped to a picture of size; empty when nothing is left. */
[[nodiscard]] Rect clip(Rect region, Size size);

/** Premultiplies width RGBA pixels in place, rounding to nearest. */
void premultiply(std::byte* pixels, int width);

/** The region of a whole decoded frame (already clipped), scaled to out. */
[[nodiscard]] Pixels cutOut(const Pixels& frame, Rect region, Size out);

/** Whether file holds bytes at offset at. */
[[nodiscard]] bool startsWith(std::span<const std::byte> file,
                              std::string_view bytes, std::size_t at = 0);

/** The error for an empty region or output. */
[[nodiscard]] Error emptyRead();

/** Whether file starts like a JPEG. */
[[nodiscard]] bool isJpeg(std::span<const std::byte> file);
/** A JPEG decoder on libjpeg-turbo. */
[[nodiscard]] std::expected<std::unique_ptr<Decoder>, Error> openJpeg(
    std::span<const std::byte> file);

/** Whether file starts like a PNG. */
[[nodiscard]] bool isPng(std::span<const std::byte> file);
/** A PNG decoder on libpng, row by row. */
[[nodiscard]] std::expected<std::unique_ptr<Decoder>, Error> openPng(
    std::span<const std::byte> file);

/** Whether file is a RIFF WebP. */
[[nodiscard]] bool isWebp(std::span<const std::byte> file);
/** A WebP decoder on libwebp. */
[[nodiscard]] std::expected<std::unique_ptr<Decoder>, Error> openWebp(
    std::span<const std::byte> file);

/** Whether file is an AVIF (an ISO BMFF with an avif or avis brand). */
[[nodiscard]] bool isAvif(std::span<const std::byte> file);
/** An AVIF decoder on libavif with dav1d. */
[[nodiscard]] std::expected<std::unique_ptr<Decoder>, Error> openAvif(
    std::span<const std::byte> file);

/** Whether file is a JPEG XL codestream or container. */
[[nodiscard]] bool isJxl(std::span<const std::byte> file);
/** A JPEG XL decoder on libjxl. */
[[nodiscard]] std::expected<std::unique_ptr<Decoder>, Error> openJxl(
    std::span<const std::byte> file);

/** Whether file starts like a GIF (87a or 89a). */
[[nodiscard]] bool isGif(std::span<const std::byte> file);
/** A GIF's first frame on giflib (an animated one included). */
[[nodiscard]] std::expected<std::unique_ptr<Decoder>, Error> openGif(
    std::span<const std::byte> file);
/** Whether a GIF has more than one frame, by its blocks alone. */
[[nodiscard]] bool gifAnimated(std::span<const std::byte> file);
/** A GIF's frames, composed one over the other as browsers do. */
[[nodiscard]] std::expected<std::unique_ptr<Animation>, Error> openGifAnimation(
    std::span<const std::byte> file);

/** Whether a WebP has more than one frame, by its chunks alone. */
[[nodiscard]] bool webpAnimated(std::span<const std::byte> file);
/** An animated WebP's frames, on libwebp's WebPAnimDecoder. */
[[nodiscard]] std::expected<std::unique_ptr<Animation>, Error>
openWebpAnimation(std::span<const std::byte> file);

/** Whether an AVIF is a sequence of more than one image (parsed only). */
[[nodiscard]] bool avifAnimated(std::span<const std::byte> file);
/** An AVIF sequence's images, on libavif. */
[[nodiscard]] std::expected<std::unique_ptr<Animation>, Error>
openAvifAnimation(std::span<const std::byte> file);

/** Whether file is an SVG: its root, past a BOM, the XML declaration,
 * comments and a DOCTYPE, is `<svg`. */
[[nodiscard]] bool isSvg(std::span<const std::byte> file);
/** An SVG decoder on lunasvg, a region drawn at the size asked. */
[[nodiscard]] std::expected<std::unique_ptr<Decoder>, Error> openSvg(
    std::span<const std::byte> file);

/** Whether file may be a camera's RAW (TIFF-based, ORF, RW2, RAF, CR3). */
[[nodiscard]] bool maybeRaw(std::span<const std::byte> file);
/** A RAW decoder on LibRaw. */
[[nodiscard]] std::expected<std::unique_ptr<Decoder>, Error> openRaw(
    std::span<const std::byte> file);

}  // namespace owl::image

#endif  // OWL_IMAGE_FORMATS_H

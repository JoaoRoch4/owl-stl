// SPDX-License-Identifier: BSD-3-Clause
// owl::image: opening a picture and reading regions of it.
#ifndef OWL_IMAGE_DECODER_H
#define OWL_IMAGE_DECODER_H

#include <cstddef>
#include <expected>
#include <memory>
#include <span>
#include <string_view>

#include "owl/image/image.h"
#include "owl/image/orientation.h"

namespace owl::image {

/**
 * One picture, read on demand. The bytes it was opened from belong to the
 * caller and must outlive it. Not thread-safe: one thread at a time.
 */
class Decoder {
 public:
  virtual ~Decoder() = default;
  Decoder(const Decoder&) = delete;
  Decoder& operator=(const Decoder&) = delete;

  /** The size as stored (orientation not applied). */
  [[nodiscard]] Size size() const { return size_; }
  /** How the stored picture is turned to be shown. */
  [[nodiscard]] Orientation orientation() const { return orientation_; }
  /** Whether read() decodes only the region (else the whole picture). */
  [[nodiscard]] virtual bool regions() const = 0;
  /** The format's short name: "jpeg", "png"… */
  [[nodiscard]] virtual std::string_view format() const = 0;

  /**
   * The region of the stored picture (clipped to it), scaled to out, not
   * turned: turned() does that.
   */
  [[nodiscard]] virtual std::expected<Pixels, Error> read(Rect region,
                                                          Size out) = 0;

  /** The most bytes of pixel buffers one read() held at once: what a huge
   * picture costs (libraries' own small buffers aside). */
  [[nodiscard]] std::size_t peakBytes() const { return peak_; }

 protected:
  Decoder() = default;
  /** Notes that a read holds bytes of buffers now. */
  void noteBytes(std::size_t bytes) { peak_ = bytes > peak_ ? bytes : peak_; }

  Size size_;
  Orientation orientation_ = Orientation::kNormal;

 private:
  std::size_t peak_ = 0;
};

/** A decoder for file, the format known by its first bytes. */
[[nodiscard]] std::expected<std::unique_ptr<Decoder>, Error> open(
    std::span<const std::byte> file);

/**
 * Whether file is an animated SVG (SMIL animation elements or CSS
 * keyframes), told without drawing it. open() draws such a file still; a
 * viewer plays it with a player of its own.
 */
[[nodiscard]] bool svgAnimated(std::span<const std::byte> file);

}  // namespace owl::image

#endif  // OWL_IMAGE_DECODER_H

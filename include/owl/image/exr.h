// SPDX-License-Identifier: BSD-3-Clause
// owl::image: EXR files, whose pixels are half floats (the user, 2026-12-26:
// "é para usar EXR"), in classes as owl::texture has them for KTX2 ("cria uma
// classe igual foi no KTX2"): ExrImg is the file, ExrTex its pixels, and
// ExrProcessing turns them into 8 bits and back. By OpenEXR, with the option
// OWL_IMAGE_EXR, off by default: without it nothing is read or stored, and
// the Error says so.
#ifndef OWL_IMAGE_EXR_H
#define OWL_IMAGE_EXR_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "owl/attributes.h"
#include "owl/image/image.h"

namespace owl::image {

class ExrImg;
class ExrTex;
/** An EXR file, or why it couldn't be made or read. */
using ExrImgResult = Result<ExrImg>;
/** An EXR's pixels, or why they couldn't be read. */
using ExrTexResult = Result<ExrTex>;

/** What the numbers of an EXR are, which the file doesn't say. */
enum class ExrValues : std::uint8_t {
  kLight,   /**< Colors, in linear light: 8 bits hold them in sRGB's curve. */
  kNumbers, /**< Normals, roughness, heights: 8 bits hold them as they are. */
};

/** An EXR's pixels: RGBA, a half float a channel, rows from the top. */
class ExrTex {
 public:
  /** A half float, by its bits: 0x3C00 is 1. */
  using Half = std::uint16_t;
  using Texel = std::array<Half, 4>;

  /** Room for size; every texel is a see-through black. */
  explicit ExrTex(Size size);

  [[nodiscard]] Size size() const { return size_; }
  /** Row by row, size().width each. */
  [[nodiscard]] std::span<const Texel> texels() const OWL_LIFETIMEBOUND {
    return texels_;
  }
  [[nodiscard]] std::span<Texel> texels() OWL_LIFETIMEBOUND { return texels_; }
  /** What they take in memory. */
  [[nodiscard]] std::size_t byteCount() const {
    return texels_.size() * sizeof(Texel);
  }

 private:
  Size size_;
  std::vector<Texel> texels_;
};

/** A picture as an EXR file. */
class ExrImg {
 public:
  /** Whether bytes start as an EXR file does. */
  [[nodiscard]] static bool looksLike(std::span<const std::byte> bytes);
  /** bytes taken as an EXR file: the header is read, no pixel is. */
  [[nodiscard]] static ExrImgResult read(std::vector<std::byte> bytes);
  /** texture as a file, nothing lost (ZIP): RGB if it is opaque, else RGBA. */
  [[nodiscard]] static ExrImgResult store(const ExrTex& texture);

  /** The size, from the header. */
  [[nodiscard]] Size size() const { return size_; }
  /** The file, to write to the disk. */
  [[nodiscard]] std::span<const std::byte> bytes() const OWL_LIFETIMEBOUND {
    return bytes_;
  }

  /**
   * The pixels. A file with one channel, as a height's or a roughness's, has
   * it in red, green and blue; one with no alpha is opaque. What is over the
   * largest half float, 65504, is that one, never infinity. A file cut short
   * or broken is an error here.
   */
  [[nodiscard]] ExrTexResult decode() const;

 private:
  ExrImg(std::vector<std::byte> bytes, Size size);

  std::vector<std::byte> bytes_;
  Size size_;
};

/**
 * Between an EXR's pixels and 8 bits a channel, which is what textures are
 * made of. Keep one for many pictures: making it fills a table with what each
 * half float becomes.
 */
class ExrProcessing {
 public:
  explicit ExrProcessing(ExrValues values);

  [[nodiscard]] ExrValues values() const { return values_; }
  /** texture in 8 bits: what is under 0 or over 1 is cut there. */
  [[nodiscard]] Pixels pixels(const ExrTex& texture) const;
  /** pixels in half floats. pixels() of it gives the same ones back. */
  [[nodiscard]] ExrTex texture(const Pixels& pixels) const;
  /**
   * The next level of texture's pyramid: half of each side, rounded down and at
   * least 1, each texel the mean of what it covers. Light brighter than white
   * stays so.
   */
  [[nodiscard]] static ExrTex halved(const ExrTex& texture);

 private:
  ExrValues values_;
  std::vector<std::byte> codes_; /**< By a half float's bits. */
};

}  // namespace owl::image

#endif  // OWL_IMAGE_EXR_H

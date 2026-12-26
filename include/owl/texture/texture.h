// SPDX-License-Identifier: BSD-3-Clause
// owl::texture: a picture as a KTX2 file (UASTC + RDO + zstd, the whole mip
// pyramid), and its levels transcoded for the GPU, ASTC 4x4 or RGBA8, by the
// libktx (the user, 2026-12-18: "UASTC + zstd" on the disk, ASTC 4x4 on the
// Adreno). A file can also hold levels already in the GPU's format, ASTC 4x4
// from an encoder on the GPU (the user, 2026-12-20: "usar as threads da gpu
// com o opengl para o transcode"). No Qt: the app wraps it.
#ifndef OWL_TEXTURE_TEXTURE_H
#define OWL_TEXTURE_TEXTURE_H

#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>
#include <string>
#include <vector>

#include "owl/attributes.h"
#include "owl/image/exr.h"
#include "owl/image/image.h"

namespace owl::texture {

/** What the GPU is sent. */
enum class Gpu : std::uint8_t {
  kAstc4x4, /**< 16 bytes a 4x4 block (GL_COMPRESSED_RGBA_ASTC_4x4). */
  kRgba8,   /**< 4 bytes a pixel: for a GPU with no ASTC. */
  /**
   * 16 bytes a 6x6 block (GL_COMPRESSED_RGBA_ASTC_6x6): under half of 4x4's,
   * for a little sharpness. Only what compress() made it is; a GPU that
   * samples 4x4 samples it too.
   */
  kAstc6x6,
  /** 16 bytes an 8x8 block, half of 6x6's (GL_COMPRESSED_RGBA_ASTC_8x8). */
  kAstc8x8,
  /**
   * 8 bytes a pixel, half floats (GL_RGBA16F): light brighter than white, out
   * of an EXR (floats()). 32 times 8x8's size: not for a model's textures.
   */
  kRgba16f,
};

/** One mip level, rows from the top (as a QImage's). */
struct Level {
  std::uint32_t width = 0;
  std::uint32_t height = 0;
  std::vector<std::byte> bytes;
};

/** How hard the encoder works: the defaults are the design's. */
struct EncodeOptions {
  int uastc_level = 1;      /**< UASTC's speed and quality, 0 (fast) to 4. */
  float rdo_quality = 1.0F; /**< RDO's lambda: higher, smaller and blurrier. */
  int zstd_level = 18;      /**< 1 to 22. */
  int threads = 0;          /**< The encoder's threads; 0, half the cores. */
};

/** Why a file could not be made or read. */
enum class ErrorKind {
  kEmpty,     /**< No pixels to encode. */
  kNotKtx2,   /**< The bytes aren't a KTX2 file. */
  kCorrupt,   /**< A KTX2 file, broken or cut short. */
  kEncode,    /**< The encoder failed. */
  kTranscode, /**< The transcoder failed. */
  kPicture,   /**< Not KTX2, and owl::image couldn't read it either. */
};

/** An error, and the library's own words for it. */
struct Error {
  ErrorKind kind = ErrorKind::kCorrupt;
  std::string message;
};

/** What can fail: a T, or the Error why not (the vkg's name for the same). */
template <typename T>
using Result = std::expected<T, Error>;

class KtxImg;
class KtxTex;
/** A KTX2 file, or why it couldn't be made or read. */
using KtxImgResult = Result<KtxImg>;
/** Levels for the GPU, or why they couldn't be made. */
using KtxTexResult = Result<KtxTex>;

/**
 * Levels ready for the GPU (KtxImg::transcode): levels()[0] is the largest
 * sent, each next one half of it (rounded down, at least 1), down to 1x1.
 */
class KtxTex {
 public:
  KtxTex(Gpu format, std::vector<Level> levels);

  [[nodiscard]] Gpu format() const { return format_; }
  [[nodiscard]] std::span<const Level> levels() const OWL_LIFETIMEBOUND {
    return levels_;
  }
  /** The largest level's size. */
  [[nodiscard]] std::uint32_t width() const;
  [[nodiscard]] std::uint32_t height() const;
  /** What the GPU holds: every level's bytes. */
  [[nodiscard]] std::size_t byteCount() const;

 private:
  Gpu format_;
  std::vector<Level> levels_;
};

/**
 * pixels' mip pyramid down to 1x1: the pixels themselves first, then each
 * level averaged down to half the one before (GL's sizes), as encode()
 * makes it. For an encoder of the app's own (one on the GPU).
 */
[[nodiscard]] std::vector<owl::image::Pixels> pyramid(
    owl::image::Pixels pixels);

/**
 * pixels (RGBA8, premultiplied) and their pyramid as blocks (kAstc4x4,
 * kAstc6x6 or kAstc8x8) on the CPU, by astcenc at its fastest, for
 * KtxImg::store(). A 768x432 picture took 30 to 330 ms on one core of a PC,
 * against 2.3 to 4.6 s for encode()'s UASTC with RDO. In 4x4 it comes out
 * sharper than that (36 to 62 dB, not 35 to 51) in a file up to 40% larger; in
 * 6x6, a third to a half smaller than 4x4 (31 to 52 dB); in 8x8, half of 6x6
 * for some 3 dB less (42 to 50 dB on photos, 27 on a painting; 2026-12-24). For
 * many pictures at once, one a thread (the user, 2026-12-24: "fica só criando
 * thumbnails com 100% do processador"), so one thread each unless told
 * otherwise. Any thread, several at a time.
 *
 * effort is astcenc's quality, 0 (its fastest) to 100: at 60 a 2048x2048
 * texture in 8x8 takes six times as long, half a second on four cores, and
 * comes out 1 to 2 dB better. For an app's own textures, made once (the
 * user, 2026-12-26: "Usa 8x8").
 */
[[nodiscard]] KtxTexResult compress(const owl::image::Pixels& pixels,
                                    Gpu blocks = Gpu::kAstc4x4, int threads = 1,
                                    int effort = 0);

/**
 * An EXR's pixels and their pyramid in half floats (kRgba16f), nothing
 * compressed, for KtxImg::store(): what `ktx create --format
 * R16G16B16A16_SFLOAT` makes (the user, 2026-12-26: "é para usar EXR").
 */
[[nodiscard]] KtxTexResult floats(owl::image::ExrTex texture);
/** One level of a kRgba16f texture, 0 the largest, as an EXR's pixels. */
[[nodiscard]] Result<owl::image::ExrTex> exrOf(const KtxTex& texture,
                                               std::size_t level = 0);

/**
 * A picture as a KTX2 file, the bytes of a thumbnail on the disk: the whole
 * mip pyramid in UASTC with RDO, or levels already in the GPU's format
 * (store()), the levels compressed by zstd.
 */
class KtxImg {
 public:
  /**
   * pixels (RGBA8, premultiplied, as owl::image gives them) encoded, each
   * level made from the one before. Slow (the encoder): never on a thread
   * that shows things.
   */
  [[nodiscard]] static KtxImgResult encode(const owl::image::Pixels& pixels,
                                           EncodeOptions options = {});
  /**
   * texture's levels kept as they are (ASTC or RGBA8, an encode the app
   * made itself), compressed by zstd at zstd_level (1 to 22; 3 takes a
   * fifth of the time of 18 on ASTC, for 8% more bytes). The levels must be
   * a pyramid's top: each next one half the one before (GL's rule), each
   * the bytes its format takes at its size.
   */
  [[nodiscard]] static KtxImgResult store(const KtxTex& texture,
                                          int zstd_level = 3);
  /** Whether bytes start as a KTX2 file does (its 12-byte identifier). */
  [[nodiscard]] static bool looksLike(std::span<const std::byte> bytes);
  /** bytes taken as a KTX2 file: the header is read, no level is. */
  [[nodiscard]] static KtxImgResult read(std::vector<std::byte> bytes);

  /** The base level's size, from the header. */
  [[nodiscard]] owl::image::Size size() const { return size_; }
  /** The file, to write to the disk. */
  [[nodiscard]] std::span<const std::byte> bytes() const OWL_LIFETIMEBOUND {
    return bytes_;
  }

  /**
   * The levels as format, from the smallest whose longer side is at least
   * side (the base when side is larger, or 0) down to the file's last. A
   * UASTC file is transcoded; an ASTC one is sent as it is, 6x6 and 8x8 too, or
   * decoded to RGBA8 when format is RGBA8; an RGBA8 one is sent as RGBA8 (the
   * KtxTex says which). One in half floats is only given as kRgba16f, and that
   * only of one. A file cut short or broken is an error here.
   */
  [[nodiscard]] KtxTexResult transcode(Gpu format, std::uint32_t side) const;

 private:
  KtxImg(std::vector<std::byte> bytes, owl::image::Size size);

  std::vector<std::byte> bytes_;
  owl::image::Size size_;
};

}  // namespace owl::texture

#endif  // OWL_TEXTURE_TEXTURE_H

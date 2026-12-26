// SPDX-License-Identifier: BSD-3-Clause
// owl::texture over the libktx: the encoder (UASTC + RDO, then zstd), the
// file of levels already encoded (store), and the transcoder (UASTC to ASTC
// 4x4 or RGBA8, one table per block; ASTC 4x4 decoded to RGBA8).
#include <ktx.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "khandle.h"
#include "levels.h"
#include "owl/image/image.h"
#include "owl/texture/texture.h"

namespace owl::texture {

namespace {

// VK_FORMAT_R8G8B8A8_UNORM: the pixels as given (premultiplied, linear
// values as the app's scene graph takes them). The number, not Vulkan's
// header: this library never sees Vulkan.
constexpr ktx_uint32_t kVkFormatRgba8 = 37;
// VK_FORMAT_R16G16B16A16_SFLOAT: 8 bytes a pixel.
constexpr ktx_uint32_t kVkFormatRgba16f = 97;
// VK_FORMAT_ASTC_4x4_UNORM_BLOCK: 16 bytes a 4x4 block, linear like RGBA8.
constexpr ktx_uint32_t kVkFormatAstc4x4 = 157;
// VK_FORMAT_ASTC_6x6_UNORM_BLOCK: the same bytes for 36 pixels, not 16.
constexpr ktx_uint32_t kVkFormatAstc6x6 = 165;
// VK_FORMAT_ASTC_8x8_UNORM_BLOCK: and for 64.
constexpr ktx_uint32_t kVkFormatAstc8x8 = 171;

// The pixels a block's side covers; 1, no blocks.
constexpr std::uint32_t blockSide(Gpu format) {
  switch (format) {
    case Gpu::kAstc4x4:
      return 4;
    case Gpu::kAstc6x6:
      return 6;
    case Gpu::kAstc8x8:
      return 8;
    case Gpu::kRgba8:
    case Gpu::kRgba16f:
      break;
  }
  return 1;
}

constexpr ktx_uint32_t vkFormatOf(Gpu format) {
  switch (format) {
    case Gpu::kAstc4x4:
      return kVkFormatAstc4x4;
    case Gpu::kAstc6x6:
      return kVkFormatAstc6x6;
    case Gpu::kAstc8x8:
      return kVkFormatAstc8x8;
    case Gpu::kRgba16f:
      return kVkFormatRgba16f;
    case Gpu::kRgba8:
      break;
  }
  return kVkFormatRgba8;
}

// The ASTC blocks of an app's own encode (KtxImg::store()); none otherwise.
constexpr std::optional<Gpu> astcOf(ktx_uint32_t vk_format) {
  for (const Gpu blocks : {Gpu::kAstc4x4, Gpu::kAstc6x6, Gpu::kAstc8x8}) {
    if (vkFormatOf(blocks) == vk_format) return blocks;
  }
  return std::nullopt;
}

constexpr ktx_uint32_t packOf(Gpu blocks) {
  switch (blocks) {
    case Gpu::kAstc6x6:
      return KTX_PACK_ASTC_BLOCK_DIMENSION_6x6;
    case Gpu::kAstc8x8:
      return KTX_PACK_ASTC_BLOCK_DIMENSION_8x8;
    case Gpu::kAstc4x4:
    case Gpu::kRgba8:
    case Gpu::kRgba16f:
      break;
  }
  return KTX_PACK_ASTC_BLOCK_DIMENSION_4x4;
}

// A KTX2 file's first 12 bytes: «KTX 20»\r\n\x1A\n.
constexpr std::array<std::uint8_t, 12> kMagic{
    0xAB, 0x4B, 0x54, 0x58, 0x20, 0x32, 0x30, 0xBB, 0x0D, 0x0A, 0x1A, 0x0A};

std::unexpected<Error> failure(ErrorKind kind, std::string message) {
  return std::unexpected{Error{.kind = kind, .message = std::move(message)}};
}

std::unexpected<Error> failure(ErrorKind kind, std::string_view what,
                               KTX_error_code code) {
  return failure(kind, std::format("{}: {}", what, ktxErrorString(code)));
}

// The encoder's threads: the options' own, or half the cores, at least one.
// The UASTC RDO is almost all of an encode (perf in the OwlView's X11 run,
// 2026-12-20), and the basisu splits each level's blocks among the threads
// (the user, 2026-12-20: "mais threads"). Half, so the rest of the app (the
// lists, the decoders, the player) keeps the other half.
ktx_uint32_t encoderThreads(int asked) {
  if (asked > 0) return static_cast<ktx_uint32_t>(asked);
  return std::max(1U, std::thread::hardware_concurrency() / 2);
}

// The libktx reads bytes as ktx_uint8_t: the same bytes, another type.
const ktx_uint8_t* asKtx(std::span<const std::byte> bytes) {
  return std::bit_cast<const ktx_uint8_t*>(bytes.data());
}

// The bytes one level of format takes at width x height: a partial ASTC
// block is a whole one.
std::size_t levelBytes(Gpu format, std::uint32_t width, std::uint32_t height) {
  const std::uint32_t side = blockSide(format);
  if (side == 1) {
    return std::size_t{width} * height * (format == Gpu::kRgba16f ? 8 : 4);
  }
  return std::size_t{(width + side - 1) / side} * ((height + side - 1) / side) *
         16;
}

// The file, read: zstd undone, the levels in the libktx's memory.
Result<Ktx2> load(std::span<const std::byte> ktx2,
                  ktxTextureCreateFlags flags) {
  if (!KtxImg::looksLike(ktx2))
    return failure(ErrorKind::kNotKtx2, "not a KTX2 file");
  ktxTexture2* raw = nullptr;
  const KTX_error_code code =
      ktxTexture2_CreateFromMemory(asKtx(ktx2), ktx2.size(), flags, &raw);
  Ktx2 texture{raw};
  if (code != KTX_SUCCESS) return failure(ErrorKind::kCorrupt, "KTX2", code);
  return texture;
}

// A new texture, its levels still to be set.
Result<Ktx2> blank(ktx_uint32_t vk_format, std::uint32_t width,
                   std::uint32_t height, ktx_uint32_t levels) {
  ktxTextureCreateInfo info{};
  info.vkFormat = vk_format;
  info.baseWidth = width;
  info.baseHeight = height;
  info.baseDepth = 1;
  info.numDimensions = 2;
  info.numLevels = levels;
  info.numLayers = 1;
  info.numFaces = 1;
  info.isArray = KTX_FALSE;
  info.generateMipmaps = KTX_FALSE;
  ktxTexture2* raw = nullptr;
  const KTX_error_code code =
      ktxTexture2_Create(&info, KTX_TEXTURE_CREATE_ALLOC_STORAGE, &raw);
  Ktx2 texture{raw};
  if (code != KTX_SUCCESS) {
    return failure(ErrorKind::kEncode, "ktxTexture2_Create", code);
  }
  return texture;
}

// The smallest level whose longer side still covers side; 0 asks for all.
ktx_uint32_t firstLevel(const ktxTexture2& texture, std::uint32_t side) {
  ktx_uint32_t first = 0;
  if (side == 0) return first;
  for (ktx_uint32_t i = 1; i < texture.numLevels; ++i) {
    const std::uint32_t longer =
        std::max({1U, texture.baseWidth >> i, texture.baseHeight >> i});
    if (longer < side) break;
    first = i;
  }
  return first;
}

// Where level i's bytes are in texture's data.
Result<std::span<const std::byte>> levelData(ktxTexture2* texture,
                                             ktx_uint32_t i) {
  auto* base = ktxTexture(texture);
  const std::span<const ktx_uint8_t> data{ktxTexture_GetData(base),
                                          ktxTexture_GetDataSize(base)};
  ktx_size_t offset = 0;
  if (const auto code = ktxTexture_GetImageOffset(base, i, 0, 0, &offset);
      code != KTX_SUCCESS) {
    return failure(ErrorKind::kCorrupt, std::format("level {}", i), code);
  }
  const ktx_size_t bytes = ktxTexture_GetImageSize(base, i);
  if (offset > data.size() || bytes > data.size() - offset) {
    return failure(ErrorKind::kCorrupt, "level past the data");
  }
  return std::as_bytes(data.subspan(offset, bytes));
}

// texture's levels from first on, as a texture of their own. The libktx
// decodes every level a texture has, on one thread: a 1536x2048 page's small
// level cost as much as the page, over a second on the phone in a debug build
// (simpleperf in the OwlView, 2026-12-22).
Result<Ktx2> levelsFrom(ktxTexture2* texture, ktx_uint32_t first) {
  auto small = blank(
      texture->vkFormat, std::max(1U, texture->baseWidth >> first),
      std::max(1U, texture->baseHeight >> first), texture->numLevels - first);
  if (!small) return small;
  for (ktx_uint32_t i = first; i < texture->numLevels; ++i) {
    const auto bytes = levelData(texture, i);
    if (!bytes) return std::unexpected{bytes.error()};
    if (const auto code =
            ktxTexture_SetImageFromMemory(ktxTexture(small->get()), i - first,
                                          0, 0, asKtx(*bytes), bytes->size());
        code != KTX_SUCCESS) {
      return failure(ErrorKind::kCorrupt, std::format("level {}", i), code);
    }
  }
  return small;
}

// pixels and their pyramid as a texture still to be compressed, each level
// averaged down from the one before it.
Result<Ktx2> plain(const owl::image::Pixels& pixels) {
  if (pixels.empty()) return failure(ErrorKind::kEmpty, "no pixels");
  const auto width = static_cast<std::uint32_t>(pixels.size.width);
  const auto height = static_cast<std::uint32_t>(pixels.size.height);
  const auto count = levels::count(width, height);
  auto texture = blank(kVkFormatRgba8, width, height, count);
  if (!texture) return texture;
  auto* base = ktxTexture(texture->get());
  owl::image::Pixels level;
  const owl::image::Pixels* from = &pixels;
  for (ktx_uint32_t i = 0; i < count; ++i) {
    if (i > 0) {
      level = levels::next(*from);
      from = &level;
    }
    const auto bytes = levels::packed(*from);
    if (const auto code = ktxTexture_SetImageFromMemory(
            base, i, 0, 0, std::bit_cast<const ktx_uint8_t*>(bytes.data()),
            bytes.size());
        code != KTX_SUCCESS) {
      return failure(ErrorKind::kEncode, std::format("level {}", i), code);
    }
  }
  return texture;
}

// loaded's levels from first down, copied out.
Result<std::vector<Level>> levelsOut(ktxTexture2* loaded, ktx_uint32_t first) {
  std::vector<Level> made;
  for (ktx_uint32_t i = first; i < loaded->numLevels; ++i) {
    const auto level = levelData(loaded, i);
    if (!level) return std::unexpected{level.error()};
    made.push_back(Level{.width = std::max(1U, loaded->baseWidth >> i),
                         .height = std::max(1U, loaded->baseHeight >> i),
                         .bytes = {level->begin(), level->end()}});
  }
  return made;
}

}  // namespace

KtxTex::KtxTex(Gpu format, std::vector<Level> levels)
    : format_(format), levels_(std::move(levels)) {}

std::uint32_t KtxTex::width() const {
  return levels_.empty() ? 0 : levels_.front().width;
}

std::uint32_t KtxTex::height() const {
  return levels_.empty() ? 0 : levels_.front().height;
}

std::size_t KtxTex::byteCount() const {
  std::size_t total = 0;
  for (const auto& level : levels_) total += level.bytes.size();
  return total;
}

std::vector<owl::image::Pixels> pyramid(owl::image::Pixels pixels) {
  std::vector<owl::image::Pixels> made;
  if (pixels.empty()) return made;
  const auto count =
      levels::count(static_cast<std::uint32_t>(pixels.size.width),
                    static_cast<std::uint32_t>(pixels.size.height));
  made.reserve(count);
  made.push_back(std::move(pixels));
  while (made.size() < count) made.push_back(levels::next(made.back()));
  return made;
}

KtxTexResult compress(const owl::image::Pixels& pixels, Gpu blocks, int threads,
                      int effort) {
  if (blockSide(blocks) == 1) {
    return failure(ErrorKind::kEncode, "RGBA8 is no block format");
  }
  auto made = plain(pixels);
  if (!made) return std::unexpected{std::move(made.error())};
  const Ktx2 texture = std::move(*made);
  ktxAstcParams params{};
  params.structSize = sizeof(params);
  params.threadCount = static_cast<ktx_uint32_t>(std::max(threads, 1));
  params.blockDimension = packOf(blocks);
  params.mode = KTX_PACK_ASTC_ENCODER_MODE_LDR;
  params.qualityLevel = static_cast<ktx_uint32_t>(
      std::clamp<int>(effort, KTX_PACK_ASTC_QUALITY_LEVEL_FASTEST,
                      KTX_PACK_ASTC_QUALITY_LEVEL_EXHAUSTIVE));
  if (const auto code = ktxTexture2_CompressAstcEx(texture.get(), &params);
      code != KTX_SUCCESS) {
    return failure(ErrorKind::kEncode, "ASTC", code);
  }
  auto levels = levelsOut(texture.get(), 0);
  if (!levels) return std::unexpected{std::move(levels.error())};
  return KtxTex{blocks, std::move(*levels)};
}

KtxImg::KtxImg(std::vector<std::byte> bytes, owl::image::Size size)
    : bytes_(std::move(bytes)), size_(size) {}

bool KtxImg::looksLike(std::span<const std::byte> bytes) {
  if (bytes.size() < kMagic.size()) return false;
  return std::ranges::equal(bytes.first(kMagic.size()), kMagic,
                            [](std::byte b, std::uint8_t m) {
                              return std::to_integer<std::uint8_t>(b) == m;
                            });
}

KtxImgResult KtxImg::encode(const owl::image::Pixels& pixels,
                            EncodeOptions options) {
  auto made = plain(pixels);
  if (!made) return std::unexpected{std::move(made.error())};
  const Ktx2 texture = std::move(*made);
  auto* base = ktxTexture(texture.get());

  ktxBasisParams params{};
  params.structSize = sizeof(params);
  params.uastc = KTX_TRUE;
  params.threadCount = encoderThreads(options.threads);
  params.uastcFlags =
      static_cast<ktx_pack_uastc_flags>(std::clamp(options.uastc_level, 0, 4));
  params.uastcRDO = KTX_TRUE;
  params.uastcRDOQualityScalar = options.rdo_quality;
  if (const auto code = ktxTexture2_CompressBasisEx(texture.get(), &params);
      code != KTX_SUCCESS) {
    return failure(ErrorKind::kEncode, "UASTC", code);
  }
  if (const auto code = ktxTexture2_DeflateZstd(
          texture.get(),
          static_cast<ktx_uint32_t>(std::clamp(options.zstd_level, 1, 22)));
      code != KTX_SUCCESS) {
    return failure(ErrorKind::kEncode, "zstd", code);
  }
  ktx_uint8_t* written = nullptr;
  ktx_size_t size = 0;
  if (const auto code = ktxTexture_WriteToMemory(base, &written, &size);
      code != KTX_SUCCESS) {
    return failure(ErrorKind::kEncode, "write", code);
  }
  const KtxBytes owned{written};
  const auto view = std::as_bytes(std::span{owned.get(), size});
  return KtxImg{{view.begin(), view.end()}, pixels.size};
}

KtxTexResult floats(owl::image::ExrTex texture) {
  if (texture.size().empty()) return failure(ErrorKind::kEmpty, "no pixels");
  std::vector<Level> made;
  for (;;) {
    const auto [width, height] = texture.size();
    const auto bytes = std::as_bytes(std::as_const(texture).texels());
    made.push_back({.width = static_cast<std::uint32_t>(width),
                    .height = static_cast<std::uint32_t>(height),
                    .bytes = {bytes.begin(), bytes.end()}});
    if (width == 1 && height == 1) break;
    texture = owl::image::ExrProcessing::halved(texture);
  }
  return KtxTex{Gpu::kRgba16f, std::move(made)};
}

Result<owl::image::ExrTex> exrOf(const KtxTex& texture, std::size_t level) {
  if (texture.format() != Gpu::kRgba16f || level >= texture.levels().size()) {
    return failure(ErrorKind::kTranscode, "not in half floats");
  }
  const Level& from = texture.levels()[level];
  owl::image::ExrTex made(
      {static_cast<int>(from.width), static_cast<int>(from.height)});
  const auto to = std::as_writable_bytes(made.texels());
  if (to.size() != from.bytes.size()) {
    return failure(ErrorKind::kCorrupt, "a level of another size");
  }
  std::ranges::copy(from.bytes, to.begin());
  return made;
}

KtxImgResult KtxImg::store(const KtxTex& texture, int zstd_level) {
  const auto levels = texture.levels();
  if (levels.empty() || levels.front().width == 0 ||
      levels.front().height == 0) {
    return failure(ErrorKind::kEmpty, "no levels");
  }
  // A pyramid's top: GL's sizes, each level's bytes its format's.
  const std::uint32_t width = levels.front().width;
  const std::uint32_t height = levels.front().height;
  if (levels.size() > levels::count(width, height)) {
    return failure(ErrorKind::kEncode, "more levels than the pyramid has");
  }
  std::uint32_t w = width;
  std::uint32_t h = height;
  for (std::size_t i = 0; i < levels.size(); ++i) {
    const Level& level = levels[i];
    if (level.width != w || level.height != h) {
      return failure(ErrorKind::kEncode,
                     std::format("level {} is {}x{}, not {}x{}", i, level.width,
                                 level.height, w, h));
    }
    if (level.bytes.size() != levelBytes(texture.format(), w, h)) {
      return failure(
          ErrorKind::kEncode,
          std::format("level {} has {} bytes, not {}", i, level.bytes.size(),
                      levelBytes(texture.format(), w, h)));
    }
    w = levels::half(w);
    h = levels::half(h);
  }

  const auto made = blank(vkFormatOf(texture.format()), width, height,
                          static_cast<ktx_uint32_t>(levels.size()));
  if (!made) return std::unexpected{made.error()};
  const Ktx2& file = *made;
  auto* base = ktxTexture(file.get());
  for (std::size_t i = 0; i < levels.size(); ++i) {
    const auto& bytes = levels[i].bytes;
    if (const auto code =
            ktxTexture_SetImageFromMemory(base, static_cast<ktx_uint32_t>(i), 0,
                                          0, asKtx(bytes), bytes.size());
        code != KTX_SUCCESS) {
      return failure(ErrorKind::kEncode, std::format("level {}", i), code);
    }
  }
  if (const auto code = ktxTexture2_DeflateZstd(
          file.get(), static_cast<ktx_uint32_t>(std::clamp(zstd_level, 1, 22)));
      code != KTX_SUCCESS) {
    return failure(ErrorKind::kEncode, "zstd", code);
  }
  ktx_uint8_t* written = nullptr;
  ktx_size_t size = 0;
  if (const auto code = ktxTexture_WriteToMemory(base, &written, &size);
      code != KTX_SUCCESS) {
    return failure(ErrorKind::kEncode, "write", code);
  }
  const KtxBytes owned{written};
  const auto view = std::as_bytes(std::span{owned.get(), size});
  return KtxImg{{view.begin(), view.end()},
                {static_cast<int>(width), static_cast<int>(height)}};
}

KtxImgResult KtxImg::read(std::vector<std::byte> bytes) {
  auto texture = load(bytes, KTX_TEXTURE_CREATE_NO_FLAGS);
  if (!texture) return std::unexpected{std::move(texture.error())};
  const owl::image::Size size{static_cast<int>((*texture)->baseWidth),
                              static_cast<int>((*texture)->baseHeight)};
  return KtxImg{std::move(bytes), size};
}

KtxTexResult KtxImg::transcode(Gpu format, std::uint32_t side) const {
  auto texture = load(bytes_, KTX_TEXTURE_CREATE_LOAD_IMAGE_DATA_BIT);
  if (!texture) return std::unexpected{std::move(texture.error())};
  ktxTexture2* loaded = texture->get();
  // What the levels are once this is done.
  Gpu made_as = format;
  if ((loaded->vkFormat == kVkFormatRgba16f) != (format == Gpu::kRgba16f)) {
    return failure(ErrorKind::kTranscode,
                   format == Gpu::kRgba16f ? "not in half floats"
                                           : "in half floats, not in 8 bits");
  }
  if (format == Gpu::kRgba16f) {
    // As they are.
  } else if (ktxTexture2_NeedsTranscoding(loaded)) {
    const auto target =
        format == Gpu::kRgba8 ? KTX_TTF_RGBA32 : KTX_TTF_ASTC_4x4_RGBA;
    if (made_as != Gpu::kRgba8) made_as = Gpu::kAstc4x4;
    if (const auto code = ktxTexture2_TranscodeBasis(loaded, target, 0);
        code != KTX_SUCCESS) {
      return failure(ErrorKind::kTranscode, "transcode", code);
    }
  } else if (const auto blocks = astcOf(loaded->vkFormat)) {
    // An encode of the app's own: sent as it is, or decoded (astcenc), and
    // then only the levels asked for.
    if (format != Gpu::kRgba8) made_as = *blocks;
    if (format == Gpu::kRgba8) {
      if (const auto first = firstLevel(*loaded, side); first > 0) {
        auto small = levelsFrom(loaded, first);
        if (!small) return std::unexpected{std::move(small.error())};
        texture = std::move(small);
        loaded = texture->get();
      }
      if (const auto code = ktxTexture2_DecodeAstc(loaded);
          code != KTX_SUCCESS) {
        return failure(ErrorKind::kTranscode, "ASTC decode", code);
      }
    }
  } else if (loaded->vkFormat == kVkFormatRgba8) {
    // Plain pixels: no GPU format to make of them here.
    made_as = Gpu::kRgba8;
  } else {
    return failure(ErrorKind::kCorrupt,
                   "neither UASTC, ASTC 4x4, 6x6 or 8x8, nor RGBA8");
  }
  auto made = levelsOut(loaded, firstLevel(*loaded, side));
  if (!made) return std::unexpected{std::move(made.error())};
  return KtxTex{made_as, std::move(*made)};
}

}  // namespace owl::texture

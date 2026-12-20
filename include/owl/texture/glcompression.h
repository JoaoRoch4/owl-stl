// SPDX-License-Identifier: BSD-3-Clause
// owl::GlCompression: the format the GPU is sent textures in, ASTC 4x4 where
// the GL samples it, RGBA8 elsewhere (the user, 2026-12-20: "cria a classe
// owl::GlCompression"). Header only: current() asks owl::gl (the vkg), so
// only the code that includes this header needs the GL.
#ifndef OWL_TEXTURE_GLCOMPRESSION_H
#define OWL_TEXTURE_GLCOMPRESSION_H

#include <cstddef>
#include <cstdint>

#include "owl/gl/gl.h"
#include "owl/texture/texture.h"

namespace owl {

/** One of owl::texture::Gpu, with what the GL needs to know of it. */
class GlCompression {
 public:
  constexpr explicit GlCompression(texture::Gpu format) : format_(format) {}

  /**
   * What the current GL samples: ASTC 4x4 with
   * GL_KHR_texture_compression_astc_ldr, otherwise RGBA8, as before
   * gl::init() (no GL at all, the offscreen tests). GL thread.
   */
  [[nodiscard]] static GlCompression current() {
    return GlCompression{gl::supports(gl::Format::astc_4x4)
                             ? texture::Gpu::kAstc4x4
                             : texture::Gpu::kRgba8};
  }

  [[nodiscard]] constexpr texture::Gpu format() const { return format_; }
  /** Whether the GPU gets blocks, not pixels. */
  [[nodiscard]] constexpr bool compressed() const {
    return format_ == texture::Gpu::kAstc4x4;
  }
  /** The vkg format (gl::Texture::Desc::format). */
  [[nodiscard]] constexpr gl::Format glFormat() const {
    return compressed() ? gl::Format::astc_4x4 : gl::Format::rgba8;
  }
  /** The GL's sized internal format: GL_COMPRESSED_RGBA_ASTC_4x4 or GL_RGBA8. */
  [[nodiscard]] constexpr std::uint32_t internalFormat() const {
    return compressed() ? 0x93B0U : 0x8058U;
  }
  /** The bytes one level of width x height takes. */
  [[nodiscard]] constexpr std::size_t levelBytes(std::uint32_t width,
                                                 std::uint32_t height) const {
    return gl::level_bytes(glFormat(), width, height);
  }

  friend constexpr bool operator==(GlCompression, GlCompression) = default;

 private:
  texture::Gpu format_;
};

static_assert(GlCompression{texture::Gpu::kAstc4x4}.levelBytes(8, 8) == 64);
static_assert(GlCompression{texture::Gpu::kRgba8}.levelBytes(8, 8) == 256);

}  // namespace owl

#endif  // OWL_TEXTURE_GLCOMPRESSION_H

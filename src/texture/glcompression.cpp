// SPDX-License-Identifier: BSD-3-Clause
// owl::GlCompression: the question to the GL.
#include "owl/texture/glcompression.h"

#include "owl/gl/gl.h"

namespace owl {

GlCompression GlCompression::current() {
  return GlCompression{gl::supports(gl::Format::astc_4x4)
                           ? texture::Gpu::kAstc4x4
                           : texture::Gpu::kRgba8};
}

}  // namespace owl

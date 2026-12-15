// SPDX-License-Identifier: BSD-3-Clause
#ifndef OWL_GL_GL_H
#define OWL_GL_GL_H

/**
 * owl::gl: Upper-Level-Vulkan's vkg under owl's name (the user, 2026-12-15:
 * "Tem uma api de gles tambem", "Owl::vk e owl::gl"): the vkpipe way on
 * OpenGL ES 3.2, for drawing inside Qt Quick's GLES on Android. The namespace
 * is an alias, so owl::gl::init is vkg::init.
 *
 * vkg loads every GL function through owl::gl::init(getProcAddress), on the
 * GL thread, from the caller's loader (Qt: QOpenGLContext::getProcAddress):
 * nothing to link but libvkg.a. Only with the owl::gl target
 * (src/external/vkl).
 */

#include <vkg/vkg.hpp>  // IWYU pragma: export

namespace owl {
namespace gl = ::vkg;
}  // namespace owl

#endif  // OWL_GL_GL_H

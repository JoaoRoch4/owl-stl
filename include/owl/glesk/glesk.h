// SPDX-License-Identifier: BSD-3-Clause
#ifndef OWL_GLESK_GLESK_H
#define OWL_GLESK_GLESK_H

/**
 * owl::glesk: Upper-Level-Vulkan's glesk under owl's name (the user,
 * 2026-12-22: "Da mesma forma que tem glk faça glesk", "Juntar e seguir na
 * stl"): for OpenGL ES what owl::vk's GpuThread is for Vulkan, on top of
 * owl::gl. The namespace is an alias, so owl::glesk::GpuThread is
 * glesk::GpuThread.
 *
 * A Context is a GLES 3.2 context of its own, without a window; a GpuThread
 * is a thread that owns one, and hands each job's result over when the GPU is
 * done with it. owl::gl draws inside a context somebody else made (Qt's);
 * this is for work beside it, as encoding ASTC.
 *
 * The whole of OpenGL ES 3.2 comes with it, linked by the owl::glesk target
 * (src/external/vkl).
 */

#include <glesk/glesk.hpp>  // IWYU pragma: export

#include "owl/gl/gl.h"  // IWYU pragma: export

namespace owl {
namespace glesk = ::glesk;
}  // namespace owl

#endif  // OWL_GLESK_GLESK_H

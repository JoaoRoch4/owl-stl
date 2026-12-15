// SPDX-License-Identifier: BSD-3-Clause
#ifndef OWL_VK_VK_H
#define OWL_VK_VK_H

/**
 * owl::vk: Upper-Level-Vulkan's vkl under owl's name (the user, 2026-12-15:
 * "Owl::vk e owl::gl"). The namespace is an alias, so owl::vk::GpuFactory is
 * vkl::GpuFactory and both spellings mix freely; vkl's errors stay in ::vke.
 *
 * Only with the owl::vk target (src/external/vkl, -DOWL_VKL=ON or an app's
 * FetchContent): it brings vkl's headers and libvkl.a. vkl needs Vulkan 1.3,
 * which the Adreno 610 doesn't have (it stops at 1.1): on Android, draw with
 * owl::gl instead.
 */

#include <vkl/blit.hpp>             // IWYU pragma: export
#include <vkl/cmd.hpp>              // IWYU pragma: export
#include <vkl/gpu_global.hpp>       // IWYU pragma: export
#include <vkl/image_state.hpp>      // IWYU pragma: export
#include <vkl/ref_ptr.hpp>          // IWYU pragma: export
#include <vkl/ref_slot.hpp>         // IWYU pragma: export
#include <vkl/texture_factory.hpp>  // IWYU pragma: export

namespace owl {
namespace vk = ::vkl;
}  // namespace owl

#endif  // OWL_VK_VK_H

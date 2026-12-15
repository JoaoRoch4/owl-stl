// SPDX-License-Identifier: BSD-3-Clause
// owl/vk/vk.h compiled on its own, inside owl-stl's build only.
#include "owl/vk/vk.h"

#include <type_traits>

static_assert(std::is_same_v<owl::vk::GpuFactory, vkl::GpuFactory>);

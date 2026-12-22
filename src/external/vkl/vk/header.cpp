// SPDX-License-Identifier: BSD-3-Clause
// owl/vk/vk.h compiled on its own, inside owl-stl's build only.
// First: it needs nothing before it.
// clang-format off
#include "owl/vk/vk.h"
// clang-format on

#include <type_traits>

static_assert(std::is_same_v<owl::vk::GpuFactory, vkl::GpuFactory>);

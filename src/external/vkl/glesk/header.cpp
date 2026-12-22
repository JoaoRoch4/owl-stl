// SPDX-License-Identifier: BSD-3-Clause
// owl/glesk/glesk.h compiled on its own, inside owl-stl's build only.
// First: it needs nothing before it.
// clang-format off
#include "owl/glesk/glesk.h"
// clang-format on

#include <type_traits>

static_assert(std::is_same_v<owl::glesk::GpuThread, glesk::GpuThread>);
static_assert(std::is_same_v<owl::gl::Buffer, vkg::Buffer>);

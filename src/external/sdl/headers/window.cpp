// SPDX-License-Identifier: BSD-3-Clause
// owl/sdl/window.h compiled on its own, inside owl-stl's build only. First: it
// needs nothing before it.
// clang-format off
#include "owl/sdl/window.h"
// clang-format on

#include <type_traits>

// Each closes what it holds, so none can be copied.
static_assert(!std::is_copy_constructible_v<owl::sdl::Window>);
static_assert(std::is_nothrow_move_constructible_v<owl::sdl::Window>);

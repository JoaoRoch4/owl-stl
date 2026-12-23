// SPDX-License-Identifier: BSD-3-Clause
// owl/sdl/gles.h compiled on its own, inside owl-stl's build only. First: it
// needs nothing before it.
// clang-format off
#include "owl/sdl/gles.h"
// clang-format on

#include <type_traits>

static_assert(!std::is_copy_constructible_v<owl::sdl::GlesContext>);
static_assert(std::is_nothrow_move_constructible_v<owl::sdl::GlesContext>);
static_assert(std::is_nothrow_move_assignable_v<owl::sdl::GlesContext>);

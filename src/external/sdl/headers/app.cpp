// SPDX-License-Identifier: BSD-3-Clause
// owl/sdl/app.h compiled on its own, inside owl-stl's build only. First: it
// needs nothing before it.
// clang-format off
#include "owl/sdl/app.h"
// clang-format on

#include <type_traits>

static_assert(!std::is_copy_constructible_v<owl::sdl::App>);
static_assert(std::is_nothrow_move_constructible_v<owl::sdl::App>);
static_assert(std::is_nothrow_move_assignable_v<owl::sdl::App>);

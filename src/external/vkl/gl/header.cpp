// SPDX-License-Identifier: BSD-3-Clause
// owl/gl/gl.h compiled on its own, inside owl-stl's build only.
#include "owl/gl/gl.h"

#include <type_traits>

static_assert(std::is_same_v<owl::gl::Error, vkg::Error>);

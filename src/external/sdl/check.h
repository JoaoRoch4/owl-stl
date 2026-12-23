// SPDX-License-Identifier: BSD-3-Clause
// Inside owl::sdl only: an SDL call that answers with a bool, as a Result.
#ifndef OWL_EXTERNAL_SDL_CHECK_H
#define OWL_EXTERNAL_SDL_CHECK_H

#include <string_view>

#include "owl/sdl/error.h"

namespace owl::sdl::detail {

[[nodiscard]] inline Result<void> check(bool worked, std::string_view call) {
  if (!worked) return failed(call);
  return {};
}

}  // namespace owl::sdl::detail

#endif  // OWL_EXTERNAL_SDL_CHECK_H

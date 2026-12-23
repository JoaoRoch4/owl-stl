// SPDX-License-Identifier: BSD-3-Clause
#include "owl/sdl/error.h"

#include <SDL3/SDL_error.h>

#include <format>

namespace owl::sdl {

std::string Error::text() const {
  return why.empty() ? std::format("{} failed", call)
                     : std::format("{}: {}", call, why);
}

std::unexpected<Error> failed(std::string_view call) {
  // SDL keeps the reason for each thread, until its next failure.
  return std::unexpected{Error{std::string{call}, SDL_GetError()}};
}

}  // namespace owl::sdl

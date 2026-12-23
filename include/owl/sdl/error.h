// SPDX-License-Identifier: BSD-3-Clause
// owl::sdl: what went wrong in a call to SDL3 (owl::sdl::Result).
#ifndef OWL_SDL_ERROR_H
#define OWL_SDL_ERROR_H

#include <expected>
#include <string>
#include <string_view>

namespace owl::sdl {

/** An SDL function that failed, and SDL's reason. */
struct Error {
  std::string call; /**< The function: "SDL_CreateWindow". */
  std::string why;  /**< SDL_GetError(), read right after the call. */

  /** Both in one line, for a log or a terminal. */
  [[nodiscard]] std::string text() const;

  bool operator==(const Error&) const = default;
};

template <typename T>
using Result = std::expected<T, Error>;

/**
 * The error of the SDL call that just failed on this thread. Call it before
 * any other SDL function, which could replace the reason.
 */
[[nodiscard]] std::unexpected<Error> failed(std::string_view call);

}  // namespace owl::sdl

#endif  // OWL_SDL_ERROR_H

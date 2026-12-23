// SPDX-License-Identifier: BSD-3-Clause
// owl::sdl::Size: a width and a height.
#ifndef OWL_SDL_SIZE_H
#define OWL_SDL_SIZE_H

namespace owl::sdl {

/** A width and a height, in the unit its owner says (pixels, window units). */
struct Size {
  int width = 0;
  int height = 0;

  /** Whether there is nothing to draw on: a minimized window. */
  [[nodiscard]] constexpr bool empty() const {
    return width <= 0 || height <= 0;
  }
  bool operator==(const Size&) const = default;
};

static_assert(Size{}.empty() && Size{8, 0}.empty() && !Size{1, 1}.empty());

}  // namespace owl::sdl

#endif  // OWL_SDL_SIZE_H

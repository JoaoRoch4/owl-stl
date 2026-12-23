// SPDX-License-Identifier: BSD-3-Clause
// What SDL3 knows of the desktop around the app: screens, clipboard, theme.
#ifndef OWL_SDL_DESKTOP_H
#define OWL_SDL_DESKTOP_H

#include <cstdint>
#include <string>
#include <vector>

#include "owl/sdl/error.h"
#include "owl/sdl/size.h"

namespace owl::sdl {

/** A screen. */
struct Screen {
  std::string name;
  Size size;     /**< In window units. */
  float scale;   /**< The size the user chose for text: 1.5 is 150%. */
  float refresh; /**< Pictures a second; 0 when the system doesn't say. */
};

/** Every screen, the main one first. Needs an App, as all of these. */
[[nodiscard]] Result<std::vector<Screen>> screens();

enum class Theme : std::uint8_t { kUnknown, kLight, kDark };
[[nodiscard]] Theme theme();

/** The text on the clipboard, in UTF-8; empty when there is none. */
[[nodiscard]] std::string clipboard_text();
[[nodiscard]] Result<void> clipboard_text(const std::string& text);

/** Opens a link in the user's browser. */
[[nodiscard]] Result<void> open_url(const std::string& url);

}  // namespace owl::sdl

#endif  // OWL_SDL_DESKTOP_H

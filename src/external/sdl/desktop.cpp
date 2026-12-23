// SPDX-License-Identifier: BSD-3-Clause
#include "owl/sdl/desktop.h"

#include <SDL3/SDL_clipboard.h>
#include <SDL3/SDL_misc.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_video.h>

#include <memory>
#include <span>

#include "check.h"

namespace owl::sdl {

namespace {

struct Free {
  void operator()(void* memory) const noexcept { SDL_free(memory); }
};

}  // namespace

Result<std::vector<Screen>> screens() {
  int count = 0;
  const std::unique_ptr<SDL_DisplayID[], Free> ids{SDL_GetDisplays(&count)};
  if (!ids) return failed("SDL_GetDisplays");
  std::vector<Screen> found;
  for (const SDL_DisplayID id :
       std::span{ids.get(), static_cast<std::size_t>(count)}) {
    // Unplugged since the list was made: SDL answers null.
    const SDL_DisplayMode* const mode = SDL_GetDesktopDisplayMode(id);
    if (mode == nullptr) continue;
    const char* const name = SDL_GetDisplayName(id);
    found.push_back({.name = name == nullptr ? "" : name,
                     .size = {mode->w, mode->h},
                     .scale = SDL_GetDisplayContentScale(id),
                     .refresh = mode->refresh_rate});
  }
  return found;
}

Theme theme() {
  switch (SDL_GetSystemTheme()) {
    case SDL_SYSTEM_THEME_LIGHT:
      return Theme::kLight;
    case SDL_SYSTEM_THEME_DARK:
      return Theme::kDark;
    case SDL_SYSTEM_THEME_UNKNOWN:
      break;
  }
  return Theme::kUnknown;
}

std::string clipboard_text() {
  const std::unique_ptr<char, Free> text{SDL_GetClipboardText()};
  return text ? text.get() : "";
}

Result<void> clipboard_text(const std::string& text) {
  return detail::check(SDL_SetClipboardText(text.c_str()),
                       "SDL_SetClipboardText");
}

Result<void> open_url(const std::string& url) {
  return detail::check(SDL_OpenURL(url.c_str()), "SDL_OpenURL");
}

}  // namespace owl::sdl

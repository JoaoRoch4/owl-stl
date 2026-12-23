// SPDX-License-Identifier: BSD-3-Clause
#include "owl/sdl/app.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_video.h>

#include <algorithm>
#include <limits>

#include "check.h"

namespace owl::sdl {

namespace {

/** The name SDL gives a driver, or null to let it choose. */
constexpr const char* name_of(Driver driver) {
  switch (driver) {
    case Driver::kWayland:
      return "wayland";
    case Driver::kX11:
      return "x11";
    case Driver::kOffscreen:
      return "offscreen";
    case Driver::kAny:
      break;
  }
  return nullptr;
}
static_assert(name_of(Driver::kAny) == nullptr);
static_assert(std::string_view{name_of(Driver::kWayland)} == "wayland");

const char* or_null(const std::string& text) {
  return text.empty() ? nullptr : text.c_str();
}

}  // namespace

Result<App> App::start(AppDesc desc) {
  if (!SDL_SetAppMetadata(or_null(desc.name), or_null(desc.version),
                          or_null(desc.id))) {
    return failed("SDL_SetAppMetadata");
  }
  const char* const wanted = name_of(desc.driver);
  if (wanted != nullptr &&
      !SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, wanted,
                               SDL_HINT_OVERRIDE)) {
    return failed("SDL_SetHintWithPriority");
  }
  if (!SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
    std::unexpected<Error> error = failed("SDL_InitSubSystem");
    // SDL's own reason is "wayland not available": say what there was.
    if (wanted != nullptr) {
      error.error().why += " (asked for ";
      error.error().why += wanted;
      error.error().why += "; built with:";
      for (const std::string_view driver : drivers()) {
        error.error().why += ' ';
        error.error().why += driver;
      }
      error.error().why += ')';
    }
    return error;
  }
  return App{};
}

App& App::operator=(App&& other) noexcept {
  if (this != &other) {
    stop();
    running_ = std::exchange(other.running_, false);
  }
  return *this;
}

void App::stop() noexcept {
  if (std::exchange(running_, false)) SDL_Quit();
}

std::string_view App::driver() const {
  const char* const name = SDL_GetCurrentVideoDriver();
  return name == nullptr ? std::string_view{} : std::string_view{name};
}

std::optional<Event> App::poll() const {
  // A kind with no struct here is skipped, not taken for an empty queue.
  SDL_Event raw;
  while (SDL_PollEvent(&raw)) {
    if (std::optional<Event> event = translate(raw)) return event;
  }
  return std::nullopt;
}

std::optional<Event> App::wait(std::chrono::milliseconds longest) const {
  using Clock = std::chrono::steady_clock;
  using std::chrono::milliseconds;
  constexpr milliseconds kLongestSdl{std::numeric_limits<Sint32>::max()};
  const Clock::time_point start = Clock::now();
  SDL_Event raw;
  while (true) {
    const milliseconds left =
        longest -
        std::chrono::duration_cast<milliseconds>(Clock::now() - start);
    const milliseconds step = std::clamp(left, milliseconds{0}, kLongestSdl);
    if (!SDL_WaitEventTimeout(&raw, static_cast<Sint32>(step.count()))) {
      if (left <= kLongestSdl) return std::nullopt;
      continue;  // Longer than SDL can count in one go.
    }
    if (std::optional<Event> event = translate(raw)) return event;
  }
}

std::vector<std::string_view> drivers() {
  std::vector<std::string_view> names;
  for (int i = 0; i < SDL_GetNumVideoDrivers(); ++i) {
    names.emplace_back(SDL_GetVideoDriver(i));
  }
  return names;
}

}  // namespace owl::sdl

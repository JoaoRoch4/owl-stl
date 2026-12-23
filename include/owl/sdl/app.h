// SPDX-License-Identifier: BSD-3-Clause
// owl::sdl::App: SDL3 running, from start() to the end of the scope.
#ifndef OWL_SDL_APP_H
#define OWL_SDL_APP_H

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "owl/sdl/error.h"
#include "owl/sdl/event.h"

namespace owl::sdl {

/** Which window system SDL talks to. */
enum class Driver : std::uint8_t {
  kAny,       /**< SDL chooses, or $SDL_VIDEO_DRIVER. */
  kWayland,   /**< Wayland or nothing: never X11 through XWayland. */
  kX11,       /**< Only where SDL was built with it (SDL_X11). */
  kOffscreen, /**< No screen at all: tests. */
};

struct AppDesc {
  Driver driver = Driver::kAny;
  /** The name the system shows for the app. */
  std::string name;
  /** Reverse domain: Wayland's app_id, which finds the .desktop and icon. */
  std::string id;
  std::string version;
};

/**
 * SDL's video and events. One at a time, on the main thread, declared before
 * every Window: they have to be destroyed first.
 */
class App {
 public:
  /**
   * Starts SDL. A driver asked for here wins over the environment, and when
   * it isn't there the error lists the ones this SDL was built with.
   */
  [[nodiscard]] static Result<App> start(AppDesc desc = {});

  App(App&& other) noexcept : running_(std::exchange(other.running_, false)) {}
  App& operator=(App&& other) noexcept;
  App(const App&) = delete;
  App& operator=(const App&) = delete;
  ~App() { stop(); }

  /** The driver in use: "wayland". */
  [[nodiscard]] std::string_view driver() const;

  /** The next event waiting, or nothing. Never waits. */
  [[nodiscard]] std::optional<Event> poll() const;

  /** The next event, sleeping until one comes or the time is over. */
  [[nodiscard]] std::optional<Event> wait(
      std::chrono::milliseconds longest) const;

 private:
  App() = default;
  void stop() noexcept;

  bool running_ = true;
};

/** The window systems this SDL was built with, in the order it tries them. */
[[nodiscard]] std::vector<std::string_view> drivers();

}  // namespace owl::sdl

#endif  // OWL_SDL_APP_H

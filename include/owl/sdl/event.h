// SPDX-License-Identifier: BSD-3-Clause
// owl::sdl::Event: SDL3's events as a std::variant, one struct for each kind
// with only its own fields. A std::visit that forgets one doesn't compile.
#ifndef OWL_SDL_EVENT_H
#define OWL_SDL_EVENT_H

#include <SDL3/SDL_keycode.h>

#include <cstdint>
#include <optional>
#include <string>
#include <variant>

#include "owl/sdl/size.h"

union SDL_Event;

namespace owl::sdl {

/** Which window an event is about (Window::id()); 0 when it is about none. */
using WindowId = std::uint32_t;

/** The app was asked to end: the last window closed, Ctrl+C, a logout. */
struct Quit {};

/** The user asked to close one window. It stays open until you destroy it. */
struct CloseRequested {
  WindowId window;
};

/** The size in pixels changed: a resize, or a move to a denser screen. */
struct PixelsChanged {
  WindowId window;
  Size pixels;
};

/** The system needs the window drawn again. */
struct Exposed {
  WindowId window;
};

/** Whether any of the window can be seen now (hidden, minimized, covered). */
struct VisibilityChanged {
  WindowId window;
  bool visible;
};

/** The keyboard came to the window, or left it. */
struct FocusChanged {
  WindowId window;
  bool focused;
};

/** A key went down or up. */
struct Key {
  WindowId window;
  SDL_Keycode
      code;        /**< What the key means in the user's layout: SDLK_ESCAPE. */
  SDL_Keymod mods; /**< Held with it: SDL_KMOD_CTRL. */
  bool down;
  bool repeat; /**< Sent again because the key is held. */
};

/** Text typed, in UTF-8. Only after Window::take_text(true). */
struct Text {
  WindowId window;
  std::string text;
};

/** The mouse moved. In window units, not pixels: times Window::density(). */
struct PointerMoved {
  WindowId window;
  float x;
  float y;
  float dx;
  float dy;
};

/** A mouse button went down or up. */
struct PointerButton {
  WindowId window;
  std::uint8_t button; /**< SDL_BUTTON_LEFT and the others. */
  std::uint8_t clicks; /**< 2 on a double click. */
  bool down;
  float x;
  float y;
};

/** The wheel turned; y is positive away from the user. */
struct Wheel {
  WindowId window;
  float x;
  float y;
};

/** A finger on a touch screen, each place from 0 to 1 across the window. */
struct Finger {
  enum class Phase : std::uint8_t { kDown, kMoved, kUp, kCanceled };
  WindowId window;
  std::uint64_t finger;
  Phase phase;
  float x;
  float y;
};

/** A file dropped on the window. */
struct FileDropped {
  WindowId window;
  std::string path;
};

using Event =
    std::variant<Quit, CloseRequested, PixelsChanged, Exposed,
                 VisibilityChanged, FocusChanged, Key, Text, PointerMoved,
                 PointerButton, Wheel, Finger, FileDropped>;

/**
 * An SDL event as one of the above, or nothing for the kinds that have none
 * here. For an app that reads SDL's queue itself (Dear ImGui's backend wants
 * the raw event); the others use App::poll().
 */
[[nodiscard]] std::optional<Event> translate(const SDL_Event& raw);

/** Handlers for std::visit, one lambda for each event of interest. */
template <typename... Handlers>
struct On : Handlers... {
  using Handlers::operator()...;
};

}  // namespace owl::sdl

#endif  // OWL_SDL_EVENT_H

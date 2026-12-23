// SPDX-License-Identifier: BSD-3-Clause
#include "owl/sdl/event.h"

#include <SDL3/SDL_events.h>

namespace owl::sdl {

namespace {

Finger finger_event(const SDL_TouchFingerEvent& touch, Finger::Phase phase) {
  return {touch.windowID, touch.fingerID, phase, touch.x, touch.y};
}

}  // namespace

std::optional<Event> translate(const SDL_Event& raw) {
  const WindowId window = raw.window.windowID;  // Read only for window events.
  switch (raw.type) {
    case SDL_EVENT_QUIT:
      return Quit{};
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
      return CloseRequested{window};
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
      return PixelsChanged{window, {raw.window.data1, raw.window.data2}};
    case SDL_EVENT_WINDOW_EXPOSED:
      return Exposed{window};
    case SDL_EVENT_WINDOW_SHOWN:
    case SDL_EVENT_WINDOW_RESTORED:
      return VisibilityChanged{window, true};
    case SDL_EVENT_WINDOW_HIDDEN:
    case SDL_EVENT_WINDOW_MINIMIZED:
    case SDL_EVENT_WINDOW_OCCLUDED:
      return VisibilityChanged{window, false};
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
      return FocusChanged{window, true};
    case SDL_EVENT_WINDOW_FOCUS_LOST:
      return FocusChanged{window, false};
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
      return Key{raw.key.windowID, raw.key.key, raw.key.mod, raw.key.down,
                 raw.key.repeat};
    case SDL_EVENT_TEXT_INPUT:
      return Text{raw.text.windowID, raw.text.text};
    case SDL_EVENT_MOUSE_MOTION:
      return PointerMoved{raw.motion.windowID, raw.motion.x, raw.motion.y,
                          raw.motion.xrel, raw.motion.yrel};
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
      return PointerButton{raw.button.windowID, raw.button.button,
                           raw.button.clicks,   raw.button.down,
                           raw.button.x,        raw.button.y};
    case SDL_EVENT_MOUSE_WHEEL: {
      // "Natural" scrolling comes with its sign turned; undone, so that y
      // always means the same.
      const float sign =
          raw.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1.0F : 1.0F;
      return Wheel{raw.wheel.windowID, raw.wheel.x * sign, raw.wheel.y * sign};
    }
    case SDL_EVENT_FINGER_DOWN:
      return finger_event(raw.tfinger, Finger::Phase::kDown);
    case SDL_EVENT_FINGER_MOTION:
      return finger_event(raw.tfinger, Finger::Phase::kMoved);
    case SDL_EVENT_FINGER_UP:
      return finger_event(raw.tfinger, Finger::Phase::kUp);
    case SDL_EVENT_FINGER_CANCELED:
      return finger_event(raw.tfinger, Finger::Phase::kCanceled);
    case SDL_EVENT_DROP_FILE:
      if (raw.drop.data == nullptr) return std::nullopt;
      return FileDropped{raw.drop.windowID, raw.drop.data};
    default:
      return std::nullopt;
  }
}

}  // namespace owl::sdl

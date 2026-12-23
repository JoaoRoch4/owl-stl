// SPDX-License-Identifier: BSD-3-Clause
#include "owl/sdl/window.h"

#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_video.h>

#include <array>

#include "check.h"

namespace owl::sdl {

namespace {

using detail::check;

struct Attribute {
  SDL_GLAttr name;
  int value;
};

// What each kind of drawing asks of the window before it exists: one overload
// each. The answer is the flag it needs.
Result<SDL_WindowFlags> prepare(const NoGraphics&) { return SDL_WindowFlags{}; }
Result<SDL_WindowFlags> prepare(const Vulkan&) { return SDL_WINDOW_VULKAN; }
Result<SDL_WindowFlags> prepare(const Gles& gles) {
  // They are global to SDL: another window's would stay without this.
  SDL_GL_ResetAttributes();
  const auto wanted = std::to_array<Attribute>({
      {SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES},
      {SDL_GL_CONTEXT_MAJOR_VERSION, gles.major},
      {SDL_GL_CONTEXT_MINOR_VERSION, gles.minor},
      {SDL_GL_CONTEXT_FLAGS, gles.debug ? SDL_GL_CONTEXT_DEBUG_FLAG : 0},
      {SDL_GL_DOUBLEBUFFER, 1},
      {SDL_GL_RED_SIZE, 8},
      {SDL_GL_GREEN_SIZE, 8},
      {SDL_GL_BLUE_SIZE, 8},
      {SDL_GL_ALPHA_SIZE, gles.alpha ? 8 : 0},
      {SDL_GL_MULTISAMPLEBUFFERS, gles.samples > 0 ? 1 : 0},
      {SDL_GL_MULTISAMPLESAMPLES, gles.samples},
  });
  for (const Attribute& attribute : wanted) {
    if (!SDL_GL_SetAttribute(attribute.name, attribute.value)) {
      return failed("SDL_GL_SetAttribute");
    }
  }
  SDL_WindowFlags flags = SDL_WINDOW_OPENGL;
  if (gles.alpha) flags |= SDL_WINDOW_TRANSPARENT;
  return flags;
}

}  // namespace

void Window::Close::operator()(SDL_Window* window) const noexcept {
  SDL_DestroyWindow(window);
}

Result<Window> Window::create(const WindowDesc& desc) {
  const Result<SDL_WindowFlags> graphics =
      std::visit([](const auto& kind) { return prepare(kind); }, desc.graphics);
  if (!graphics) return std::unexpected{graphics.error()};

  SDL_WindowFlags flags = *graphics | SDL_WINDOW_HIGH_PIXEL_DENSITY;
  if (desc.resizable) flags |= SDL_WINDOW_RESIZABLE;
  if (desc.hidden) flags |= SDL_WINDOW_HIDDEN;
  if (desc.fullscreen) flags |= SDL_WINDOW_FULLSCREEN;
  Handle handle{SDL_CreateWindow(desc.title.c_str(), desc.size.width,
                                 desc.size.height, flags)};
  if (!handle) return failed("SDL_CreateWindow");
  return Window{std::move(handle), desc.graphics};
}

WindowId Window::id() const { return SDL_GetWindowID(handle()); }

// The questions below fail only for a window that isn't one: the size stays 0,
// which every drawing loop already skips.
Size Window::size() const {
  Size size;
  static_cast<void>(SDL_GetWindowSize(handle(), &size.width, &size.height));
  return size;
}

Size Window::pixels() const {
  Size size;
  static_cast<void>(
      SDL_GetWindowSizeInPixels(handle(), &size.width, &size.height));
  return size;
}

float Window::density() const { return SDL_GetWindowPixelDensity(handle()); }

bool Window::unseen() const {
  constexpr SDL_WindowFlags kUnseen =
      SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED | SDL_WINDOW_OCCLUDED;
  return (SDL_GetWindowFlags(handle()) & kUnseen) != 0;
}

Result<void> Window::title(const std::string& text) {
  return check(SDL_SetWindowTitle(handle(), text.c_str()),
               "SDL_SetWindowTitle");
}

Result<void> Window::resize(Size size) {
  return check(SDL_SetWindowSize(handle(), size.width, size.height),
               "SDL_SetWindowSize");
}

Result<void> Window::show() {
  return check(SDL_ShowWindow(handle()), "SDL_ShowWindow");
}

Result<void> Window::hide() {
  return check(SDL_HideWindow(handle()), "SDL_HideWindow");
}

Result<void> Window::fullscreen(bool on) {
  return check(SDL_SetWindowFullscreen(handle(), on),
               "SDL_SetWindowFullscreen");
}

Result<void> Window::take_text(bool on) {
  return on ? check(SDL_StartTextInput(handle()), "SDL_StartTextInput")
            : check(SDL_StopTextInput(handle()), "SDL_StopTextInput");
}

Result<void> Window::settle() {
  return check(SDL_SyncWindow(handle()), "SDL_SyncWindow");
}

}  // namespace owl::sdl

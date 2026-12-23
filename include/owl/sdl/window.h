// SPDX-License-Identifier: BSD-3-Clause
// owl::sdl::Window: an SDL3 window, closed at the end of its scope.
#ifndef OWL_SDL_WINDOW_H
#define OWL_SDL_WINDOW_H

#include <memory>
#include <string>
#include <utility>
#include <variant>

#include "owl/sdl/error.h"
#include "owl/sdl/event.h"
#include "owl/sdl/size.h"

struct SDL_Window;

namespace owl::sdl {

/** Nothing of SDL's draws in the window. */
struct NoGraphics {
  bool operator==(const NoGraphics&) const = default;
};

/**
 * OpenGL ES draws in it, through a GlesContext (owl/sdl/gles.h). It is part of
 * the window because the system picks the pixel format when it makes one.
 */
struct Gles {
  int major = 3;
  int minor = 2;
  int samples = 0;    /**< Of each pixel, for smooth edges; 0 for none. */
  bool alpha = false; /**< Whether the desktop shows through the window. */
  bool debug = false; /**< A context that reports its errors (KHR_debug). */

  bool operator==(const Gles&) const = default;
};

/** Vulkan draws in it, through a surface (owl/sdl/vulkan.h). */
struct Vulkan {
  bool operator==(const Vulkan&) const = default;
};

using Graphics = std::variant<NoGraphics, Gles, Vulkan>;

struct WindowDesc {
  std::string title;
  Size size{1280, 720}; /**< In window units; pixels() says how many pixels. */
  Graphics graphics;
  bool resizable = true;
  bool hidden = false; /**< Until show(). */
  bool fullscreen = false;
};

/** One window. Main thread only, and gone before the App. */
class Window {
 public:
  [[nodiscard]] static Result<Window> create(const WindowDesc& desc);

  /** What the events call it. */
  [[nodiscard]] WindowId id() const;
  /** In window units: what create() and the pointer's events use. */
  [[nodiscard]] Size size() const;
  /** In pixels: the size to draw at. */
  [[nodiscard]] Size pixels() const;
  /** Pixels in one window unit: 1.5 on a screen scaled to 150%. */
  [[nodiscard]] float density() const;
  /** Whether nothing of it can be seen: hidden, minimized or covered. */
  [[nodiscard]] bool unseen() const;
  [[nodiscard]] const Graphics& graphics() const { return graphics_; }

  // Each asks the window system, which may answer later or refuse.
  [[nodiscard]] Result<void> title(const std::string& text);
  [[nodiscard]] Result<void> resize(Size size);
  [[nodiscard]] Result<void> show();
  [[nodiscard]] Result<void> hide();
  [[nodiscard]] Result<void> fullscreen(bool on);
  /** Starts or ends the Text events, and the on-screen keyboard's. */
  [[nodiscard]] Result<void> take_text(bool on);
  /** Waits until the system has done what was asked above. */
  [[nodiscard]] Result<void> settle();

  /** SDL's own, for what this class doesn't have. Still owned by it. */
  [[nodiscard]] SDL_Window* handle() const { return handle_.get(); }

 private:
  struct Close {
    void operator()(SDL_Window* window) const noexcept;
  };
  using Handle = std::unique_ptr<SDL_Window, Close>;

  Window(Handle handle, Graphics graphics)
      : handle_(std::move(handle)), graphics_(graphics) {}

  Handle handle_;
  Graphics graphics_;
};

}  // namespace owl::sdl

#endif  // OWL_SDL_WINDOW_H

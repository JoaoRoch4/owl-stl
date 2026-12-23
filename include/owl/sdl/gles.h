// SPDX-License-Identifier: BSD-3-Clause
// owl::sdl::GlesContext: OpenGL ES drawing in an SDL3 window. No GL header:
// proc() finds the functions, and is what vkg::init() (owl::gl) takes.
#ifndef OWL_SDL_GLES_H
#define OWL_SDL_GLES_H

#include <utility>

#include "owl/attributes.h"
#include "owl/sdl/error.h"
#include "owl/sdl/window.h"

struct SDL_GLContextState;

namespace owl::sdl {

/** The GLES context of one window, which has to outlive it. */
class GlesContext {
 public:
  /** A window made with `.graphics = Gles{…}`. The context is left current. */
  [[nodiscard]] static Result<GlesContext> create(
      const Window& window OWL_LIFETIMEBOUND);

  GlesContext(GlesContext&& other) noexcept
      : window_(other.window_), context_(std::exchange(other.context_, {})) {}
  GlesContext& operator=(GlesContext&& other) noexcept;
  GlesContext(const GlesContext&) = delete;
  GlesContext& operator=(const GlesContext&) = delete;
  ~GlesContext() { destroy(); }

  /** Draws in this window from now on, on this thread. */
  [[nodiscard]] Result<void> make_current() const;
  /** Shows what was drawn. */
  [[nodiscard]] Result<void> swap() const;
  /** Screen refreshes each swap() waits for: 1 is vsync, 0 doesn't wait. */
  [[nodiscard]] Result<void> swap_interval(int refreshes) const;
  /** The samples of a pixel the system really gave. */
  [[nodiscard]] int samples() const;

  /** A GL function by its name, or null. Needs a current context. */
  [[nodiscard]] static void (*proc(const char* name))();

 private:
  GlesContext(SDL_Window* window, SDL_GLContextState* context)
      : window_(window), context_(context) {}
  void destroy() noexcept;

  SDL_Window* window_;
  SDL_GLContextState* context_;
};

}  // namespace owl::sdl

#endif  // OWL_SDL_GLES_H

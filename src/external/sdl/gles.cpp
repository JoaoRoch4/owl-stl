// SPDX-License-Identifier: BSD-3-Clause
#include "owl/sdl/gles.h"

#include <SDL3/SDL_video.h>

#include <variant>

#include "check.h"

namespace owl::sdl {

using detail::check;

Result<GlesContext> GlesContext::create(const Window& window) {
  if (!std::holds_alternative<Gles>(window.graphics())) {
    return std::unexpected{
        Error{"GlesContext::create",
              "the window wasn't made with .graphics = owl::sdl::Gles{}"}};
  }
  SDL_GLContextState* const context = SDL_GL_CreateContext(window.handle());
  if (context == nullptr) return failed("SDL_GL_CreateContext");
  return GlesContext{window.handle(), context};
}

GlesContext& GlesContext::operator=(GlesContext&& other) noexcept {
  if (this != &other) {
    destroy();
    window_ = other.window_;
    context_ = std::exchange(other.context_, {});
  }
  return *this;
}

void GlesContext::destroy() noexcept {
  // It fails only for a context that is already gone: nothing left to do.
  if (context_ != nullptr) {
    static_cast<void>(SDL_GL_DestroyContext(std::exchange(context_, {})));
  }
}

Result<void> GlesContext::make_current() const {
  return check(SDL_GL_MakeCurrent(window_, context_), "SDL_GL_MakeCurrent");
}

Result<void> GlesContext::swap() const {
  return check(SDL_GL_SwapWindow(window_), "SDL_GL_SwapWindow");
}

Result<void> GlesContext::swap_interval(int refreshes) const {
  return check(SDL_GL_SetSwapInterval(refreshes), "SDL_GL_SetSwapInterval");
}

int GlesContext::samples() const {
  int samples = 0;
  static_cast<void>(SDL_GL_GetAttribute(SDL_GL_MULTISAMPLESAMPLES, &samples));
  return samples;
}

void (*GlesContext::proc(const char* name))() {
  return SDL_GL_GetProcAddress(name);
}

}  // namespace owl::sdl

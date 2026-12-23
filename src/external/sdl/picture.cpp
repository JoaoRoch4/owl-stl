// SPDX-License-Identifier: BSD-3-Clause
#include "owl/sdl/picture.h"

#include <SDL3/SDL_surface.h>

#include <cstring>
#include <memory>

#include "check.h"

namespace owl::sdl {

namespace {

struct Destroy {
  void operator()(SDL_Surface* surface) const noexcept {
    SDL_DestroySurface(surface);
  }
};
using Surface = std::unique_ptr<SDL_Surface, Destroy>;

// Bytes in this order in memory, whatever the machine's.
constexpr SDL_PixelFormat kFormat = SDL_PIXELFORMAT_RGBA32;

/** SDL takes UTF-8 on every system, where path::string() is Windows' ANSI. */
std::string utf8(const std::filesystem::path& file) {
  const std::u8string text = file.u8string();
  return {text.begin(), text.end()};
}

}  // namespace

Result<Picture> load_picture(const std::filesystem::path& file) {
  const std::string name = utf8(file);
  const auto with_file = [&name](std::unexpected<Error> error) {
    error.error().why += ": " + name;
    return error;
  };
  const Surface read{SDL_LoadSurface(name.c_str())};
  if (!read) return with_file(failed("SDL_LoadSurface"));
  const Surface surface{SDL_ConvertSurface(read.get(), kFormat)};
  if (!surface) return with_file(failed("SDL_ConvertSurface"));

  Picture picture{.size = {surface->w, surface->h}, .texels = {}};
  const auto width = static_cast<std::size_t>(surface->w);
  const auto height = static_cast<std::size_t>(surface->h);
  picture.texels.resize(width * height);
  // Row by row: SDL may leave bytes between them.
  const auto* const from = static_cast<const std::byte*>(surface->pixels);
  const auto pitch = static_cast<std::size_t>(surface->pitch);
  for (std::size_t y = 0; y < height; ++y) {
    std::memcpy(&picture.texels[y * width], from + (y * pitch),
                width * sizeof(Picture::Texel));
  }
  return picture;
}

Result<void> save_png(const Picture& picture,
                      const std::filesystem::path& file) {
  const Size size = picture.size;
  if (size.empty() ||
      picture.texels.size() != static_cast<std::size_t>(size.width) *
                                   static_cast<std::size_t>(size.height)) {
    return std::unexpected{
        Error{"save_png", "the picture's size and texels don't match"}};
  }
  // A copy, though SDL only reads: its surfaces take no const pixels.
  std::vector<Picture::Texel> texels = picture.texels;
  constexpr int kTexel = sizeof(Picture::Texel);
  const Surface surface{SDL_CreateSurfaceFrom(
      size.width, size.height, kFormat, texels.data(), size.width * kTexel)};
  if (!surface) return failed("SDL_CreateSurfaceFrom");
  return detail::check(SDL_SavePNG(surface.get(), utf8(file).c_str()),
                       "SDL_SavePNG");
}

}  // namespace owl::sdl

// SPDX-License-Identifier: BSD-3-Clause
// owl::sdl::Picture: an image in memory, read and written by SDL3 alone.
// owl::image reads more formats, a piece at a time; this is for an app that
// has SDL and no other library.
#ifndef OWL_SDL_PICTURE_H
#define OWL_SDL_PICTURE_H

#include <array>
#include <cstdint>
#include <filesystem>
#include <vector>

#include "owl/sdl/error.h"
#include "owl/sdl/size.h"

namespace owl::sdl {

/** RGBA, 8 bits each, straight alpha, rows from the top, nothing between. */
struct Picture {
  using Texel = std::array<std::uint8_t, 4>;

  Size size;
  std::vector<Texel> texels;

  bool operator==(const Picture&) const = default;
};

/** Reads a PNG, JPEG or BMP, told apart by what is in it. Any thread. */
[[nodiscard]] Result<Picture> load_picture(const std::filesystem::path& file);

/** Writes a PNG. Any thread. */
[[nodiscard]] Result<void> save_png(const Picture& picture,
                                    const std::filesystem::path& file);

}  // namespace owl::sdl

#endif  // OWL_SDL_PICTURE_H

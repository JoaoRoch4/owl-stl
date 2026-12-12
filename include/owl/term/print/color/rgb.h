// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_TERM_PRINT_COLOR_RGB_H
#define OWL_TERM_PRINT_COLOR_RGB_H

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>

/**
 * @file
 * The colors of a terminal's text, as data (from maestro-build's
 * src/ui/palette.h, the user, 2026-12-09: "hoje a gente já criou uma classe
 * que faz o texto ser colorido aí a gente já pode criar outra que faz a
 * interface ser colorida também e isso tudo dentro de uma hierarquia"; in
 * owl-stl since 2026-12-12: "principalmente as cores").
 */

namespace owl::term::print::color {

/** A color as a terminal's 24-bit escapes and FTXUI's Color::RGB take it. */
struct Rgb {
  std::uint8_t r = 0; /**< Red. */
  std::uint8_t g = 0; /**< Green. */
  std::uint8_t b = 0; /**< Blue. */
  bool operator==(const Rgb&) const = default;
};

/**
 * One of the sixteen colors a terminal names; its theme says what they
 * look like, so they suit its background.
 */
enum class Named : std::uint8_t {
  kDefault, /**< The terminal's own text color. */
  kRed,
  kGreen,
  kYellow,
  kBlue,
  kMagenta,
  kCyan,
  kBrightBlue,
  kBrightCyan,
};

/** A named color's 24-bit value, for a screen that draws only those. */
struct NamedRgb {
  Named named = Named::kDefault; /**< The color. */
  Rgb rgb;                       /**< Its value. */
};

/** How a text is weighed: bold, underlined, a color. */
struct Weight {
  bool bold = false;             /**< Bold. */
  bool underline = false;        /**< Underlined. */
  Named color = Named::kDefault; /**< Its color; kDefault keeps it. */
  bool operator==(const Weight&) const = default;
};

/**
 * The named colors' 24-bit values (the user, 2026-12-09: "e use truecolor
 * de 24 bits rgb"): a window draws these, not the terminal's theme;
 * kDefault has none, the terminal's text color stays.
 */
inline constexpr auto kNamedRgb = std::to_array<NamedRgb>({
    {.named = Named::kRed, .rgb = {.r = 240, .g = 80, .b = 80}},
    {.named = Named::kGreen, .rgb = {.r = 110, .g = 210, .b = 120}},
    {.named = Named::kYellow, .rgb = {.r = 235, .g = 200, .b = 90}},
    {.named = Named::kBlue, .rgb = {.r = 90, .g = 140, .b = 235}},
    {.named = Named::kMagenta, .rgb = {.r = 210, .g = 120, .b = 225}},
    {.named = Named::kCyan, .rgb = {.r = 90, .g = 205, .b = 225}},
    {.named = Named::kBrightBlue, .rgb = {.r = 140, .g = 175, .b = 255}},
    {.named = Named::kBrightCyan, .rgb = {.r = 140, .g = 235, .b = 255}},
});

/** named's 24-bit value; nullopt for the terminal's own (kDefault). */
constexpr std::optional<Rgb> rgb_of(Named named) {
  const auto found = std::ranges::find(kNamedRgb, named, &NamedRgb::named);
  if (found == kNamedRgb.end()) return std::nullopt;
  return found->rgb;
}

/**
 * Whether black reads better than white on rgb: its brightness as the eye
 * weighs the three (ITU-R BT.601), out of 255.
 */
constexpr bool light(Rgb rgb) {
  return ((299 * rgb.r) + (587 * rgb.g) + (114 * rgb.b)) / 1000 >= 140;
}

}  // namespace owl::term::print::color

#endif  // OWL_TERM_PRINT_COLOR_RGB_H

// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_TERM_PRINT_COLOR_GRADIENT_H
#define OWL_TERM_PRINT_COLOR_GRADIENT_H

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>

#include "owl/term/print/color/rgb.h"

namespace owl::term::print::color {

/** From when (seconds, or any count) a gradient is a color, and which. */
struct GradientStop {
  std::int64_t from = 0; /**< Where this color begins. */
  Rgb rgb;               /**< The color there. */
};

/**
 * How long something took, as a background (maestro's heat, the user,
 * 2026-12-09: "De cor de fundo verde ameralo de até vinho escuro +5m
 * dependo do tempo +15m vermelho 255", "o fundo verde é quando passa de 1m
 * antes é fundo do terminal senao fica tudo verde", "e bota um verde mais
 * suave"): a soft green from a minute, amber at three, dark wine at five,
 * lighter to red 255 at fifteen and after.
 */
inline constexpr auto kHeat = std::to_array<GradientStop>({
    {.from = 60, .rgb = {.r = 58, .g = 102, .b = 72}},    // a soft green
    {.from = 180, .rgb = {.r = 214, .g = 150, .b = 30}},  // amber
    {.from = 300, .rgb = {.r = 94, .g = 18, .b = 36}},    // dark wine
    {.from = 900, .rgb = {.r = 255, .g = 0, .b = 0}},     // red 255
});

/**
 * The color at at, a mix of the two stops around it; under the first stop,
 * the first; past the last, the last.
 */
template <std::size_t N>
constexpr Rgb gradient_at(const std::array<GradientStop, N>& stops,
                          std::int64_t at) {
  static_assert(N > 0, "a gradient needs a stop");
  at = std::max(at, stops.front().from);
  const auto next = std::ranges::find_if(
      stops, [at](const GradientStop& stop) { return stop.from > at; });
  if (next == stops.end()) return stops.back().rgb;
  const GradientStop& to = *next;
  const GradientStop& from = *std::prev(next);
  const auto mix = [&](std::uint8_t a, std::uint8_t b) {
    return static_cast<std::uint8_t>(
        a + ((b - a) * (at - from.from) / (to.from - from.from)));
  };
  return {.r = mix(from.rgb.r, to.rgb.r),
          .g = mix(from.rgb.g, to.rgb.g),
          .b = mix(from.rgb.b, to.rgb.b)};
}

/** The color at at; none under the first stop. */
template <std::size_t N>
constexpr std::optional<Rgb> gradient(const std::array<GradientStop, N>& stops,
                                      std::int64_t at) {
  if (at < stops.front().from) return std::nullopt;
  return gradient_at(stops, at);
}

}  // namespace owl::term::print::color

#endif  // OWL_TERM_PRINT_COLOR_GRADIENT_H

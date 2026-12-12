// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_TERM_PRINT_COLOR_PAINT_H
#define OWL_TERM_PRINT_COLOR_PAINT_H

#include <algorithm>
#include <array>
#include <cstdint>
#include <ostream>

// termcolor, from vcpkg (BSD-3-Clause, Ihor Kalnytskyi; see NOTICE): the
// user, 2026-12-01, "usa o termcolor para o script ser compatível com o
// Windows". indicators ships a copy of its own under the same include
// guard: in a file that has both, termcolor's header must come first, or
// its 24-bit color<r, g, b> is missing.
#include <termcolor/termcolor.hpp>

#include "owl/term/print/color/rgb.h"

namespace owl::term::print::color {

/** A color or a weight put on a stream, as termcolor's functions are. */
using Paint = std::ostream& (*)(std::ostream&);

/**
 * A 24-bit color for the text, as a Paint (the user, 2026-12-09: "e que
 * aceita true color rgb tambem"). termcolor's 24-bit colors are templates
 * (the color is in the escape the function writes), so it is made at
 * compile time, and a constexpr table of colors can take it.
 */
template <std::uint8_t kR, std::uint8_t kG, std::uint8_t kB>
inline constexpr Paint kInk = &termcolor::color<kR, kG, kB, char>;

/** A 24-bit background, as a Paint. */
template <std::uint8_t kR, std::uint8_t kG, std::uint8_t kB>
inline constexpr Paint kPaper = &termcolor::on_color<kR, kG, kB, char>;

namespace detail {

/** A named color and termcolor's function for it. */
struct NamedPaint {
  Named named;
  Paint paint;
};

inline constexpr auto kNamedPaints = std::to_array<NamedPaint>({
    {.named = Named::kRed, .paint = &termcolor::red<char>},
    {.named = Named::kGreen, .paint = &termcolor::green<char>},
    {.named = Named::kYellow, .paint = &termcolor::yellow<char>},
    {.named = Named::kBlue, .paint = &termcolor::blue<char>},
    {.named = Named::kMagenta, .paint = &termcolor::magenta<char>},
    {.named = Named::kCyan, .paint = &termcolor::cyan<char>},
    {.named = Named::kBrightBlue, .paint = &termcolor::bright_blue<char>},
    {.named = Named::kBrightCyan, .paint = &termcolor::bright_cyan<char>},
});

}  // namespace detail

/** termcolor's function for named; nullptr for the terminal's own. */
constexpr Paint paint_of(Named named) {
  const auto found = std::ranges::find(detail::kNamedPaints, named,
                                       &detail::NamedPaint::named);
  return found == detail::kNamedPaints.end() ? nullptr : found->paint;
}

/** weight put on out: bold, underlined, its color. */
inline void put_weight(std::ostream& out, const Weight& weight) {
  if (weight.bold) out << termcolor::bold;
  if (weight.underline) out << termcolor::underline;
  if (const Paint paint = paint_of(weight.color)) out << paint;
}

}  // namespace owl::term::print::color

#endif  // OWL_TERM_PRINT_COLOR_PAINT_H

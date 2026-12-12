// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_TERM_PRINT_TERMLOOK_H
#define OWL_TERM_PRINT_TERMLOOK_H

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <ostream>
#include <string>
#include <utility>

// termcolor before anything that may bring indicators' copy (see paint.h).
#include <termcolor/termcolor.hpp>

#include "owl/term/print/color/gradient.h"
#include "owl/term/print/color/paint.h"
#include "owl/term/print/color/rgb.h"
#include "owl/term/print/color/theme.h"
#include "owl/term/print/color/tones.h"

namespace owl::term::print {

/**
 * The colors a TermLook puts on a terminal, as constants it reads when the
 * program compiles: each part's tones (kParts), the background's gradient
 * by the seconds a line took (kShade, in steps of kShadeStep), where a
 * line's seconds are (seconds()), which of color::kThemes a line is drawn
 * in (theme(), chosen while the program runs) and how a part is weighed
 * (weight()).
 */
template <class P>
concept TermPalette = requires(const typename P::Context& context,
                               typename P::Part part, bool shaded) {
  { P::kParts.size() } -> std::convertible_to<std::size_t>;
  {
    P::kParts[0]
  } -> std::convertible_to<const color::PartTones<typename P::Part>&>;
  { P::kShade.front() } -> std::convertible_to<const color::GradientStop&>;
  { P::kShadeStep } -> std::convertible_to<std::int64_t>;
  { P::theme(context) } -> std::convertible_to<std::size_t>;
  { P::seconds(context) } -> std::convertible_to<std::int64_t>;
  { P::weight(part, context, shaded) } -> std::convertible_to<color::Weight>;
};

namespace detail {

/** The three palettes of the parts: on the terminal's own background, on a
 * dark shade, on a light one. */
inline constexpr std::size_t kOnTerminal = 0;
inline constexpr std::size_t kOnDark = 1;
inline constexpr std::size_t kOnLight = 2;

/** A part's paints in the three palettes. */
template <class Part>
struct PartPaints {
  Part part;
  std::array<color::Paint, 3> tones;
};

/** P's part kIndex as paints: the 24-bit ones instantiated from its
 * constants (kInk). */
template <class P, std::size_t kIndex>
constexpr PartPaints<typename P::Part> part_paints() {
  constexpr color::PartTones<typename P::Part> kTones = P::kParts[kIndex];
  return {
      .part = kTones.part,
      .tones = {
          {color::paint_of(kTones.on_terminal),
           color::kInk<kTones.on_dark.r, kTones.on_dark.g, kTones.on_dark.b>,
           color::kInk<kTones.on_light.r, kTones.on_light.g,
                       kTones.on_light.b>}}};
}

template <class P, std::size_t... kIndex>
constexpr std::array<PartPaints<typename P::Part>, sizeof...(kIndex)>
make_part_paints(std::index_sequence<kIndex...> /*indices*/) {
  return {{part_paints<P, kIndex>()...}};
}

/** All of P's parts as paints, made when the program compiles. */
template <class P>
inline constexpr auto kPartPaints =
    make_part_paints<P>(std::make_index_sequence<P::kParts.size()>{});

/** A shade's background, and which palette reads on it. */
struct Shade {
  color::Paint background;
  std::size_t tone;
};

/** The gradient's shades: one each kShadeStep, from the first stop to the
 * last. */
template <class P>
inline constexpr std::size_t kShadeCount =
    static_cast<std::size_t>((P::kShade.back().from - P::kShade.front().from) /
                             P::kShadeStep) +
    1;

template <class P, std::size_t kIndex>
constexpr Shade shade_at() {
  constexpr color::Rgb kRgb = color::gradient_at(
      P::kShade, P::kShade.front().from +
                     (static_cast<std::int64_t>(kIndex) * P::kShadeStep));
  return {.background = color::kPaper<kRgb.r, kRgb.g, kRgb.b>,
          .tone = color::light(kRgb) ? kOnLight : kOnDark};
}

template <class P, std::size_t... kIndex>
constexpr std::array<Shade, sizeof...(kIndex)> make_shades(
    std::index_sequence<kIndex...> /*indices*/) {
  return {{shade_at<P, kIndex>()...}};
}

/** P's gradient as a table of shades, made when the program compiles. */
template <class P>
inline constexpr auto kShades =
    make_shades<P>(std::make_index_sequence<kShadeCount<P>>{});

/** A theme's background as a shade, and whether the theme draws it. */
struct ThemeBack {
  bool painted;
  Shade shade;
};

template <std::size_t kIndex>
constexpr ThemeBack theme_back_at() {
  constexpr color::Theme kTheme = color::kThemes[kIndex];
  return {
      .painted = kTheme.paints_back,
      .shade = {.background =
                    color::kPaper<kTheme.back.r, kTheme.back.g, kTheme.back.b>,
                .tone = color::light(kTheme.back) ? kOnLight : kOnDark}};
}

template <std::size_t... kIndex>
constexpr std::array<ThemeBack, sizeof...(kIndex)> make_theme_backs(
    std::index_sequence<kIndex...> /*indices*/) {
  return {{theme_back_at<kIndex>()...}};
}

/** Every theme's background, made when the program compiles: a theme picked
 * while it runs only chooses among them. */
inline constexpr auto kThemeBacks =
    make_theme_backs(std::make_index_sequence<color::kThemes.size()>{});

/**
 * The shade of a line that took seconds, in the theme at index theme: under
 * the first stop the theme's background, or nullptr for a theme that leaves
 * the terminal's (an unknown index is the default theme).
 */
template <class P>
const Shade* shade_of(std::int64_t seconds, std::size_t theme) {
  if (seconds < P::kShade.front().from) {
    const ThemeBack& back = kThemeBacks[theme < kThemeBacks.size() ? theme : 0];
    return back.painted ? &back.shade : nullptr;
  }
  const auto step = static_cast<std::size_t>(
      (seconds - P::kShade.front().from) / P::kShadeStep);
  return &kShades<P>[std::min(step, kShades<P>.size() - 1)];
}

}  // namespace detail

/**
 * P's colors on a terminal, by termcolor (maestro's, the user, 2026-12-01:
 * "usa o termcolor para o script ser compatível com o Windows"): under the
 * first stop of P's gradient the background of the line's theme (the user,
 * 2026-12-12: "desenha o fundo tbm"), or, in a theme that leaves the
 * terminal's, the named colors, which follow the terminal's theme; over the
 * first stop the background by how long the line took. On a background, the
 * 24-bit colors that read on it, and each row is a band of it (lead() and
 * trail()). termcolor's 24-bit
 * colors are templates (the color is in the escape the function writes), so
 * they come from P's constants when the program compiles, the background in
 * steps of P::kShadeStep.
 */
template <TermPalette P>
class TermLook {
 public:
  /** A line's parts. */
  using Part = typename P::Part;
  /** What a line knows besides its parts. */
  using Context = typename P::Context;

  static_assert(P::kShadeStep > 0, "the shade's step must be positive");
  static_assert(P::kShade.size() > 0, "the shade needs a stop");

  /** part's colors, in context, out to out. */
  static void put(std::ostream& out, Part part, const Context& context) {
    const std::int64_t seconds = P::seconds(context);
    const detail::Shade* shade =
        detail::shade_of<P>(seconds, P::theme(context));
    const std::size_t tone =
        shade == nullptr ? detail::kOnTerminal : shade->tone;
    if (shade != nullptr) out << shade->background;
    const auto& paints = detail::kPartPaints<P>;
    if (const auto look =
            std::ranges::find(paints, part, &detail::PartPaints<Part>::part);
        look != paints.end() && look->tones[tone] != nullptr) {
      out << look->tones[tone];
    }
    color::put_weight(
        out, P::weight(part, context, seconds >= P::kShade.front().from));
  }

  /** The colors taken away. */
  static void end(std::ostream& out) { out << termcolor::reset; }

  /** n columns of the line's background: a row's indent. */
  static void lead(std::ostream& out, const Context& context, std::size_t n) {
    const detail::Shade* shade =
        detail::shade_of<P>(P::seconds(context), P::theme(context));
    if (shade == nullptr) {
      out << std::string(n, ' ');
      return;
    }
    out << shade->background << std::string(n, ' ') << termcolor::reset;
  }

  /**
   * n columns of the line's background after a row's pieces, then the erase
   * to the row's end (ESC[K), which paints the last column too; nothing on
   * the terminal's own background.
   */
  static void trail(std::ostream& out, const Context& context, std::size_t n) {
    const detail::Shade* shade =
        detail::shade_of<P>(P::seconds(context), P::theme(context));
    if (shade == nullptr) return;
    out << shade->background << std::string(n, ' ') << "\x1b[K"
        << termcolor::reset;
  }
};

}  // namespace owl::term::print

#endif  // OWL_TERM_PRINT_TERMLOOK_H

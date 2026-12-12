// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_TERM_PRINT_COLOR_TONES_H
#define OWL_TERM_PRINT_COLOR_TONES_H

#include "owl/term/print/color/rgb.h"

namespace owl::term::print::color {

/**
 * A part's color in the three palettes: on the terminal's own background (a
 * named color, the theme's), on a dark shade and on a light one (24-bit
 * colors that read on them). Part is the user's enum of a line's parts.
 */
template <class Part>
struct PartTones {
  Part part{};                         /**< The part. */
  Named on_terminal = Named::kDefault; /**< On the terminal's background. */
  Rgb on_dark;                         /**< On a dark shade. */
  Rgb on_light;                        /**< On a light shade. */
};

}  // namespace owl::term::print::color

#endif  // OWL_TERM_PRINT_COLOR_TONES_H

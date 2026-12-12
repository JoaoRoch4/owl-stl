// SPDX-License-Identifier: BSD-3-Clause

// Every owl::term header, compiled once on its own: each must build without
// the others before it, and clangd takes its flags from this file. The
// static_asserts pin the values moved from maestro's src/ui/palette.h.

#include "owl/term/print/color/gradient.h"
#include "owl/term/print/color/paint.h"
#include "owl/term/print/color/rgb.h"
#include "owl/term/print/color/theme.h"
#include "owl/term/print/color/tones.h"

namespace {

namespace color = owl::term::print::color;

// maestro's heat: green from a minute, amber at 3:00, wine at 5:00 and red
// from 15:00 on; nothing under a minute.
static_assert(color::gradient_at(color::kHeat, 60) == color::Rgb{58, 102, 72});
static_assert(color::gradient_at(color::kHeat, 5000) == color::Rgb{255, 0, 0});
static_assert(!color::gradient(color::kHeat, 59).has_value());
static_assert(color::gradient(color::kHeat, 300) == color::Rgb{94, 18, 36});

// Which text reads on a background.
static_assert(color::light(color::Rgb{214, 150, 30}));
static_assert(!color::light(color::Rgb{94, 18, 36}));

// The named colors' 24-bit values, for a screen that draws only those.
static_assert(color::rgb_of(color::Named::kRed) == color::Rgb{240, 80, 80});
static_assert(!color::rgb_of(color::Named::kDefault).has_value());

// The Vulkanic Ashes theme's first and last faces.
static_assert(color::kVulkanicAshes.frame_focused ==
              color::Rgb{0x05, 0xd9, 0xe8});
static_assert(color::kVulkanicAshes.rule == color::Rgb{0x3e, 0x3e, 0x3e});

// The terminal's own color has no termcolor function.
static_assert(color::paint_of(color::Named::kDefault) == nullptr);

}  // namespace

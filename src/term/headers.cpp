// SPDX-License-Identifier: BSD-3-Clause

// Every owl::term header, compiled once on its own: each must build without
// the others before it, and clangd takes its flags from this file. The
// static_asserts pin the values moved from maestro's src/ui/palette.h.

#include <array>
#include <cstddef>
#include <cstdint>

#include "owl/term/print/color/gradient.h"
#include "owl/term/print/color/paint.h"
#include "owl/term/print/color/rgb.h"
#include "owl/term/print/color/theme.h"
#include "owl/term/print/color/tones.h"
#include "owl/term/print/layout.h"
#include "owl/term/print/line.h"
#include "owl/term/print/logsink.h"
#include "owl/term/print/look.h"
#include "owl/term/print/terminal.h"
#include "owl/term/print/termlook.h"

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
// Its background, a dark purple, and the text on it.
static_assert(color::kVulkanicAshes.back == color::Rgb{0x26, 0x1b, 0x3a});
static_assert(color::kVulkanicAshes.text == color::Rgb{0xdd, 0xe2, 0xf4});
static_assert(!color::light(color::kVulkanicAshes.back));

// The themes a settings screen lists: the default first, each id once, and
// an unknown id is the default.
static_assert(color::kThemes.front().id == "ashes");
static_assert(color::theme_index("ubuntu") == 2);
static_assert(color::kThemes[color::theme_index("ubuntu")].back ==
              color::Rgb{0x30, 0x0a, 0x24});
static_assert(color::kThemes[color::theme_index("powershell")].back ==
              color::Rgb{0x01, 0x24, 0x56});
static_assert(!color::kThemes[color::theme_index("termux")].paints_back);
static_assert(color::light(color::kThemes[color::theme_index("light")].back));
static_assert(color::theme_index("nope") == 0);
consteval bool ids_unique() {
  for (std::size_t i = 0; i < color::kThemes.size(); ++i) {
    for (std::size_t j = i + 1; j < color::kThemes.size(); ++j) {
      if (color::kThemes[i].id == color::kThemes[j].id) return false;
    }
  }
  return true;
}
static_assert(ids_unique());

// The terminal's own color has no termcolor function.
static_assert(color::paint_of(color::Named::kDefault) == nullptr);

// A palette as a user of TermLook writes one: its parts' tones, a shade by
// the seconds, a weight per part.
namespace print = owl::term::print;
enum class TestPart { kA, kB };
struct TestPalette {
  using Part = TestPart;
  struct Context {
    std::int64_t seconds = 0;
    std::size_t theme = 0;
  };
  static constexpr auto kParts = std::to_array<color::PartTones<TestPart>>(
      {{.part = TestPart::kA,
        .on_terminal = color::Named::kRed,
        .on_dark = {255, 255, 255},
        .on_light = {0, 0, 0}}});
  static constexpr auto& kShade = color::kHeat;
  static constexpr std::int64_t kShadeStep = 15;
  static constexpr std::size_t theme(const Context& c) { return c.theme; }
  static constexpr std::int64_t seconds(const Context& c) { return c.seconds; }
  static constexpr color::Weight weight(TestPart, const Context&, bool) {
    return {};
  }
};
static_assert(print::TermPalette<TestPalette>);
static_assert(
    print::Look<print::TermLook<TestPalette>, TestPart, TestPalette::Context>);
static_assert(print::Look<print::PlainLook<TestPart, int>, TestPart, int>);

}  // namespace

// The templates' bodies compiled too, not only their concepts: TermLook's
// tables are made here from TestPalette's constants.
template class owl::term::print::TermLook<TestPalette>;
template class owl::term::print::Line<TestPart, TestPalette::Context,
                                      owl::term::print::TermLook<TestPalette>>;
template class owl::term::print::Line<
    TestPart, int, owl::term::print::PlainLook<TestPart, int>>;

# owl::term::print (plan 1 of 2) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Move maestro's terminal colors and colored line (`palette.h`, `messageline.h/.cpp`, `LineColor::wanted()`) into owl-stl as the header-only `owl-stl::term-print` (`owl::term::print`, `owl::term::print::color`), and make maestro use it through vcpkg with its output unchanged.

**Architecture:** owl-stl gains an option `OWL_STL_TERM` and an INTERFACE target `owl-stl::term-print` over vcpkg's termcolor; maestro's own palette data (its `LinePart`, its line kinds) stays in maestro, and maestro's classes (`Palette`, `TermLook`, `PlainLook`, `MessageLine`, `LineLayout`) become thin layers over the library's templates, keeping their names and signatures so maestro's tests stay as they are. Plan 2 (`owl::term::ui`, FTXUI) is written after this one lands.

**Tech Stack:** C++23, CMake ≥ 3.25, vcpkg (overlay port), termcolor, Catch2 (maestro's tests).

**Spec:** `docs/superpowers/specs/2026-12-12-owl-term-design.md`

## Global Constraints

- Namespaces exactly `owl::term::print` and `owl::term::print::color` (the user, 2026-12-12: "coloca em owl::term::ui e term::print", "e ::print::color").
- termcolor comes from vcpkg, never copied; `NOTICE` credits termcolor (BSD-3-Clause, Ihor Kalnytskyi) and FTXUI (MIT, Arthur Sonzogni).
- The core `owl-stl::owl-stl` stays dependency-free; `OWL_STL_TERM` is OFF by default.
- Every owl-stl file starts with `// SPDX-License-Identifier: BSD-3-Clause`; code, comments and docs in English; Javadoc comments; each file includes the std headers it uses (no PCH); guards `OWL_TERM_<PATH>_H`; headers under `include/owl/term/`.
- Google style: owl-stl's `.clang-format` is `BasedOnStyle: Google`; `clang-format --dry-run --Werror` clean on every file touched.
- owl-stl version 0.5.0, the same in `project()`, `vcpkg.json` and maestro's port.
- maestro: its look and output do not change; its existing tests pass untouched; its main only with a green native build and tests of the exact commit (maestro rule 7), built natively with `-j 3`; the work happens in a worktree off origin/main (the main checkout holds uncommitted work from 2026-12-10); the worktree's build is never installed over `~/.local/bin/maestro`.
- Pinned values, copied from maestro (`src/ui/palette.h`): the heat stops `{60, {58,102,72}}`, `{180, {214,150,30}}`, `{300, {94,18,36}}`, `{900, {255,0,0}}`; the shade step 15 s; `light()` is `(299r + 587g + 114b) / 1000 >= 140`; the named colors' RGB table and the Vulkanic Ashes theme's 23 values exactly as `Palette::kNamedRgb` and `Palette::kUi`.

## Review Focus

- A terminal narrower than the indent (0, 1 or 2 columns): one character per row, no indent, nothing lost. Test in Task 4 (`the rows at the narrowest widths`).
- Negative or huge seconds (a clock that went back, a run of days): no background below 60 s, the last stop's red after 900 s, no overflow. Test in Task 4 (`the background outside the stops`).
- A part with no tones in the palette (`LinePart::kSpace`): written with the background only, never a crash or a stray color. Test in Task 4 (`a part without tones`).
- `NO_COLOR` set to an empty string: maestro turns colors off on any value; that stays (a behavior change would show in maestro's logs). Test in Task 4 (`NO_COLOR empty`).
- indicators' private copy of termcolor shares termcolor's include guard: a TU that includes indicators before an owl header would lack `termcolor::color<r,g,b>`. maestro's PCH includes termcolor first; the check is maestro's build itself (Task 4 step 6), and Task 2's header comment says so.

---

### Task 1: owl-stl in Google style

**Files:**
- Create: `.clang-format`
- Modify: `.gitignore`, `CMakeLists.txt`, every C/C++ file (reformatted)

**Interfaces:**
- Produces: the style every later file is checked against; `compile_commands.json` in `build/`.

- [ ] **Step 1:** Write `.clang-format` with the single line `BasedOnStyle: Google` (after the SPDX-free YAML header `---`). Add `.cache/`, `.#*` and `\#*#` to `.gitignore`. Add `set(CMAKE_EXPORT_COMPILE_COMMANDS ON)` after `project()`.
- [ ] **Step 2: Check the effective style is Google**

Run: `diff <(clang-format --style=file --dump-config include/stl/htalk.h) <(clang-format --style=Google --dump-config --assume-filename=include/stl/htalk.h) && echo same`
Expected: `same`

- [ ] **Step 3:** Run `git ls-files -co --exclude-standard '*.c' '*.cc' '*.cpp' '*.cxx' '*.h' '*.hh' '*.hpp' | xargs clang-format -i`.
- [ ] **Step 4: Verify**

Run: `git ls-files -co --exclude-standard '*.cpp' '*.h' | xargs clang-format --dry-run --Werror && cmake -S . -B build -G Ninja >/dev/null && echo ok`
Expected: no diagnostics, `ok`.

- [ ] **Step 5: Commit** (a commit of its own, nothing else in it)

```bash
git add .clang-format .gitignore CMakeLists.txt include src tools
git commit -m "Estilo Google: o .clang-format e o projeto reformatado"
```

### Task 2: the term option, the package plumbing and owl::term::print::color

**Files:**
- Create: `include/owl/term/print/color/rgb.h`, `include/owl/term/print/color/gradient.h`, `include/owl/term/print/color/theme.h`, `include/owl/term/print/color/tones.h`, `include/owl/term/print/color/paint.h`, `src/term/headers.cpp`, `NOTICE`
- Modify: `CMakeLists.txt`, `cmake/owl-stl-config.cmake.in`, `vcpkg.json`

**Interfaces:**
- Produces (all `constexpr`/`inline`, namespace `owl::term::print::color`):
  - `struct Rgb { std::uint8_t r = 0, g = 0, b = 0; bool operator==(const Rgb&) const = default; };`
  - `enum class Named : std::uint8_t { kDefault, kRed, kGreen, kYellow, kBlue, kMagenta, kCyan, kBrightBlue, kBrightCyan };`
  - `struct NamedRgb { Named named = Named::kDefault; Rgb rgb; };` and `inline constexpr std::array<NamedRgb, 8> kNamedRgb` (maestro's values); `constexpr std::optional<Rgb> rgb_of(Named)`.
  - `struct Weight { bool bold = false; bool underline = false; Named color = Named::kDefault; bool operator==(const Weight&) const = default; };`
  - `constexpr bool light(Rgb)`.
  - `struct GradientStop { std::int64_t from = 0; Rgb rgb; };` `inline constexpr std::array<GradientStop, 4> kHeat` (the pinned stops); `template <std::size_t N> constexpr Rgb gradient_at(const std::array<GradientStop, N>& stops, std::int64_t at)` (maestro's `heat_at`: clamped to `stops.front().from`, linear mix, the last stop's color past it); `template <std::size_t N> constexpr std::optional<Rgb> gradient(const std::array<GradientStop, N>& stops, std::int64_t at)` (`nullopt` below `stops.front().from`).
  - `struct Theme` with maestro's `UiTones` fields in its order (`frame_focused` … `rule`, 23 `Rgb`s) and `inline constexpr Theme kVulkanicAshes` (maestro's `kUi` values, its comment and the user's words of 2026-12-10 kept).
  - `template <class Part> struct PartTones { Part part{}; Named on_terminal = Named::kDefault; Rgb on_dark; Rgb on_light; };`
  - In `paint.h` (includes `<termcolor/termcolor.hpp>`): `using Paint = std::ostream& (*)(std::ostream&);` `template <std::uint8_t kR, std::uint8_t kG, std::uint8_t kB> inline constexpr Paint kInk` / `kPaper` (termcolor's `color` / `on_color`); `constexpr Paint paint_of(Named)` (maestro's `kNamedPaints`; `nullptr` for `kDefault`); `inline void put_weight(std::ostream&, const Weight&)`.
- Produces (CMake): option `OWL_STL_TERM` (OFF); INTERFACE target `owl-stl-term-print`, alias and `EXPORT_NAME` `owl-stl::term-print` / `term-print`; termcolor found by `find_path(OWL_STL_TERMCOLOR_INCLUDE termcolor/termcolor.hpp REQUIRED)` (its port's CMake package sits one folder too deep), given as `$<BUILD_INTERFACE:…>`; the installed config runs the same `find_path` and appends it to `owl-stl::term-print`'s `INTERFACE_INCLUDE_DIRECTORIES`; the object library `owl-stl-term-headers` (top level only, not installed) compiling `src/term/headers.cpp`, which includes every `owl/term` header (a compile check, and clangd's compile command for them).
- Produces (vcpkg): `vcpkg.json` version `0.5.0` and a feature `term` depending on `termcolor`.

- [ ] **Step 1:** Write `src/term/headers.cpp` including every header listed above, plus these compile-time checks:

```cpp
namespace color = owl::term::print::color;
static_assert(color::gradient_at(color::kHeat, 60) == color::Rgb{58, 102, 72});
static_assert(color::gradient_at(color::kHeat, 5000) == color::Rgb{255, 0, 0});
static_assert(!color::gradient(color::kHeat, 59).has_value());
static_assert(color::gradient(color::kHeat, 300) == color::Rgb{94, 18, 36});
static_assert(color::light(color::Rgb{214, 150, 30}));
static_assert(!color::light(color::Rgb{94, 18, 36}));
static_assert(color::rgb_of(color::Named::kRed) == color::Rgb{240, 80, 80});
static_assert(!color::rgb_of(color::Named::kDefault).has_value());
static_assert(color::kVulkanicAshes.frame_focused == color::Rgb{0x05, 0xd9, 0xe8});
static_assert(color::kVulkanicAshes.rule == color::Rgb{0x3e, 0x3e, 0x3e});
static_assert(color::paint_of(color::Named::kDefault) == nullptr);
```

- [ ] **Step 2: Run it to see it fail**

Run: `cmake -S . -B build -G Ninja -DOWL_STL_TERM=ON -DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake -DVCPKG_MANIFEST_FEATURES=term && cmake --build build`
Expected: FAIL (no `OWL_STL_TERM` option or no `owl/term` headers yet).

- [ ] **Step 3:** Write the five headers, the CMake option and targets, the config's `find_path`, the `term` feature and version in `vcpkg.json`, `project(owl-stl VERSION 0.5.0 …)`, and `NOTICE` (termcolor's BSD-3-Clause text with "Copyright (c) 2013, Ihor Kalnytskyi", FTXUI's MIT text with "Copyright (c) 2019 Arthur Sonzogni", each naming its vcpkg port). `paint.h`'s comment says indicators' copy of termcolor shares the include guard, so termcolor must come first in a TU that has both.
- [ ] **Step 4: Run it to see it pass, then the install**

Run: `cmake --build build && cmake --install build --prefix /tmp/claude-10404/s/518328549481/scratchpad/term-inst && ls /tmp/claude-10404/s/518328549481/scratchpad/term-inst/include/owl/term/print/color`
Expected: build OK; the five headers listed.

- [ ] **Step 5: Style and clangd**

Run: `git ls-files -co --exclude-standard include/owl src/term | xargs clang-format --dry-run --Werror && for f in include/owl/term/print/color/*.h src/term/headers.cpp; do clangd --check=$f --check-locations=false 2>&1 | grep -E '^E\[|error' ; done; echo done`
Expected: only `done`.

- [ ] **Step 6: Commit**

```bash
git add CMakeLists.txt cmake/owl-stl-config.cmake.in vcpkg.json NOTICE include/owl src/term
git commit -m "owl::term::print::color: as cores do terminal, do maestro, sobre o termcolor do vcpkg"
```

### Task 3: owl::term::print (the layout, the looks, the line)

**Files:**
- Create: `include/owl/term/print/layout.h`, `include/owl/term/print/look.h`, `include/owl/term/print/termlook.h`, `include/owl/term/print/line.h`, `include/owl/term/print/terminal.h`
- Modify: `src/term/headers.cpp`, `CLAUDE.md`

**Interfaces:**
- Consumes: Task 2's `color` names.
- Produces (namespace `owl::term::print`):
  - `template <class Part> struct Piece { Part part{}; std::string text; bool operator==(const Piece&) const = default; };` `template <class Part> using Pieces = std::vector<Piece<Part>>;` `template <class Part> struct Row { bool indented = false; Pieces<Part> pieces; bool operator==(const Row&) const = default; };`
  - `class Layout` with `static constexpr std::string_view kIndent = "    ";` and inline `static std::string_view indent(std::size_t columns)`, `static std::vector<std::string> wrap(std::string_view text, std::size_t columns)`, `static std::size_t rows(std::string_view text, std::size_t columns)`, `template <class Part> static std::string joined(const Pieces<Part>&)`, `template <class Part> static std::vector<Row<Part>> split(const Pieces<Part>&, std::size_t columns)`: maestro's `LineLayout` bodies (and its `char_bytes`) moved as they are.
  - `template <class L, class Part, class Context> concept Look = requires(std::ostream& out, Part part, const Context& context) { L::put(out, part, context); L::end(out); };`
  - `template <class Part, class Context> struct PlainLook { static void put(std::ostream&, Part, const Context&) {} static void end(std::ostream&) {} };`
  - `template <class P> concept TermPalette`: `typename P::Part`, `typename P::Context`, `P::kParts` (a `std::array<color::PartTones<typename P::Part>, N>`), `P::kShade` (a `std::array<color::GradientStop, M>`), `P::kShadeStep` (`std::int64_t`), `P::seconds(const Context&) -> std::int64_t`, `P::weight(Part, const Context&, bool shaded) -> color::Weight`.
  - `template <TermPalette P> class TermLook { public: static void put(std::ostream& out, typename P::Part part, const typename P::Context& context); static void end(std::ostream& out); };`: maestro's `messageline.cpp` anonymous namespace (`part_paints`, `make_part_paints`, `Shade`, `kShadeCount`, `shade_at`, `make_shades`, `shade_of`) and `TermLook::put/end` moved into the class template, with `Palette::kParts` → `P::kParts`, `Palette::kHeatStops` → `P::kShade`, `kPlainUnder` → `P::kShade.front().from`, `TermLook::kShadeStep` → `P::kShadeStep`, the seconds from `P::seconds(context)`, and the weight from `P::weight(part, context, shaded)` written for every part (maestro's palette returns an empty weight for all but its text).
  - `template <class Part, class Context, Look<Part, Context> L> class Line { public: Line(Pieces<Part> pieces, Context context); std::size_t draw(std::ostream& out, std::size_t columns) const; };`: maestro's `MessageLine::draw`.
  - `bool colors_wanted();` (inline): maestro's `LineColor::wanted()` (`NO_COLOR` present → false; else `_isatty(_fileno(stdout))` on Windows, `isatty(STDOUT_FILENO)` elsewhere).

- [ ] **Step 1:** Append to `src/term/headers.cpp` a test palette and these checks:

```cpp
namespace print = owl::term::print;
enum class TestPart { kA, kB };
struct TestPalette {
  using Part = TestPart;
  struct Context { std::int64_t seconds = 0; };
  static constexpr auto kParts = std::to_array<color::PartTones<TestPart>>(
      {{.part = TestPart::kA, .on_terminal = color::Named::kRed,
        .on_dark = {255, 255, 255}, .on_light = {0, 0, 0}}});
  static constexpr auto& kShade = color::kHeat;
  static constexpr std::int64_t kShadeStep = 15;
  static constexpr std::int64_t seconds(const Context& c) { return c.seconds; }
  static constexpr color::Weight weight(TestPart, const Context&, bool) { return {}; }
};
static_assert(print::TermPalette<TestPalette>);
static_assert(print::Look<print::TermLook<TestPalette>, TestPart, TestPalette::Context>);
static_assert(print::Look<print::PlainLook<TestPart, int>, TestPart, int>);
```

- [ ] **Step 2: Run it to see it fail**

Run: `cmake --build build`
Expected: FAIL (`owl/term/print/termlook.h` not found).

- [ ] **Step 3:** Write the five headers. Update owl-stl's `CLAUDE.md`: "Os dois alvos" becomes three (the new `owl-stl::term-print`, its option, termcolor's `find_path`, the `NOTICE`), and "Quem usa" names maestro's port.
- [ ] **Step 4: Run it to see it pass; then a behavior check against maestro's expectation**

Run: `cmake --build build` (Expected: OK). Then build and run a scratch program (not committed) in `/tmp/claude-10404/s/518328549481/scratchpad/term-check/` against the Task 2 install prefix that draws `Line<TestPart, TestPalette::Context, TermLook<TestPalette>>({{TestPart::kA, "abcdefghijklmnop"}}, {0}).draw(out, 10)` and checks that `draw` returns 3 and `out.str()` is red + `"abcdefghi"` + reset + `"\n"`, then `"    "` + red + `"jklmn"` + reset + `"\n"`, then `"    "` + red + `"op"` + reset + `"\n"` (at 10 columns the first row holds 9 characters and the indented ones 5; red is `termcolor::red`'s escape, reset `termcolor::reset`'s), with `termcolor::colorize(out)` applied first.
Expected: the program prints `ok`.

- [ ] **Step 5: Style, clangd, version check, commit and push**

Run: the Task 2 step 5 command over `include/owl/term/print/*.h` too.

```bash
git add include/owl/term/print src/term/headers.cpp CLAUDE.md
git commit -m "owl::term::print: a linha do maestro em templates (Layout, Look, TermLook, Line)"
git push origin main
REF=$(git rev-parse HEAD); curl -fsSL "https://github.com/JoaoRoch4/owl-stl/archive/$REF.tar.gz" | sha512sum
```

Expected: the push succeeds; note `REF` and the SHA512 for Task 4.

### Task 4: maestro uses owl::term::print

All of this task happens in `~/projects/maestro-build/.claude/worktrees/owl-term-print`, branch `claude/owl-term-print`, created with `git worktree add .claude/worktrees/owl-term-print -b claude/owl-term-print origin/main`.

**Files:**
- Create: `ports/owl-stl/portfile.cmake`, `ports/owl-stl/vcpkg.json`
- Modify: `vcpkg.json`, `CMakePresets.json`, `CMakeLists.txt`, `src/ui/palette.h`, `src/ui/messageline.h`, `src/ui/messageline.cpp`, `src/ui/linecolor.cpp`, `tests/test_messageline.cpp` (new cases only), `CLAUDE.md`

**Interfaces:**
- Consumes: Tasks 2 and 3, from the package `owl-stl 0.5` (`owl-stl::term-print`).
- Produces (maestro, names and signatures unchanged): `Rgb`, `Named`, `Weight`, `NamedRgb`, `PartTones`, `HeatStop`, `UiTones` become aliases of the library's (`PartTones` = `color::PartTones<LinePart>`, `HeatStop` = `color::GradientStop`, `UiTones` = `color::Theme`); `Palette::kHeatStops = color::kHeat`, `kNamedRgb = color::kNamedRgb`, `kUi = color::kVulkanicAshes`, `heat_at`/`heat`/`light`/`rgb_of` call `gradient_at`/`gradient`/`light`/`rgb_of`; `kParts`, `kKinds`, `tones()`, `weight(kind, shaded)` stay maestro's. A new `struct BuildPalette : Palette` meets `TermPalette` (`Part = LinePart`, `Context { LineColor::Kind kind; std::int64_t seconds; }`, `kShade = kHeatStops`, `kShadeStep = 15`, `weight(part, context, shaded)` is `Palette::weight(context.kind, shaded)` for `LinePart::kText` and `{}` otherwise). `LinePiece`, `LinePieces`, `LineRow` are aliases of `Piece<LinePart>`, `Pieces<LinePart>`, `Row<LinePart>`; `LineLayout` is `owl::term::print::Layout`; `Paint`, `kInk`, `kPaper` are the library's; `TermLook::put(out, part, kind, seconds)` forwards to `owl::term::print::TermLook<BuildPalette>::put(out, part, {kind, seconds})`, `TermLook::kShadeStep` stays 15; `PlainLook` keeps its four-argument `put`; `LineLook` stays maestro's concept; `MessageLine<Look>` keeps its constructor `(LinePieces, LineColor::Kind, std::int64_t)` and draws through an `owl::term::print::Line` with a forwarding look; `LineColor::wanted()` returns `owl::term::print::colors_wanted()`.

- [ ] **Step 1: Write the new tests** (in `tests/test_messageline.cpp`, beside the existing ones, which stay untouched)

```cpp
TEST_CASE("the rows at the narrowest widths", "[messageline]") {
  CHECK(LineLayout::rows("abc", 0) == 3);
  CHECK(LineLayout::rows("abc", 1) == 3);
  CHECK(LineLayout::wrap("abc", 2) == std::vector<std::string>{"a", "b", "c"});
  CHECK(LineLayout::indent(2).empty());
}

TEST_CASE("the background outside the stops", "[messageline]") {
  CHECK_FALSE(TermLook::heat(-5).has_value());
  CHECK(TermLook::heat(7 * 24 * 3600) == TermLook::Rgb{255, 0, 0});
}

TEST_CASE("a part without tones", "[messageline]") {
  std::ostringstream out;
  termcolor::colorize(out);
  TermLook::put(out, maestro::LinePart::kSpace,
                maestro::LineColor::Kind::kPlain, 0);
  CHECK(out.str().empty());
}

TEST_CASE("NO_COLOR empty", "[messageline]") {
  setenv("NO_COLOR", "", 1);
  CHECK_FALSE(maestro::LineColor::wanted());
  unsetenv("NO_COLOR");
}
```

- [ ] **Step 2: Run them on origin/main's code (they pin today's behavior, so they pass before the move)**

Run (in the cloud, the cheap way): `git push -u origin claude/owl-term-print && gh workflow run maestro.yml -R JoaoRoch4/maestro-build --ref claude/owl-term-print`, then poll the run as the OwlView cloud-builds skill says.
Expected: green. If one fails, today's behavior differs from the Review Focus line: fix the test to today's behavior and tell the user.

- [ ] **Step 3:** Write the port: OwlView's `ports/owl-stl/portfile.cmake` and `vcpkg.json` (`~/projects/OwlView/ports/owl-stl/`) copied, with Task 3's `REF`/`SHA512`, version `0.5.0`, a feature `term` (`termcolor`; `-DOWL_STL_TERM=ON` through `vcpkg_check_features`), and `OWL_STL_TERM` added to `MAYBE_UNUSED_VARIABLES`. Add `{"name": "owl-stl", "features": ["term"]}` to `vcpkg.json`, `"VCPKG_OVERLAY_PORTS": "${sourceDir}/ports/owl-stl"` to the presets `termux` and `fedora` (the tests' presets inherit them), and in `CMakeLists.txt` `find_package(owl-stl 0.5 CONFIG REQUIRED)` and `owl-stl::term-print` linked `PUBLIC` to `maestro_core`.
- [ ] **Step 4:** Rewrite `palette.h`, `messageline.h`, `messageline.cpp` and `linecolor.cpp` as the Interfaces block says; `messageline.cpp` keeps only `TermLook::put/end`. Each comment that quoted the user stays beside the code it explains, or moves into owl-stl with it.
- [ ] **Step 5: Cloud run on the branch**

Run: `git push && gh workflow run maestro.yml -R JoaoRoch4/maestro-build --ref claude/owl-term-print`, then poll.
Expected: green, with `owl-stl` built by vcpkg and no other port rebuilt (the run's vcpkg step lists only `owl-stl` as built).

- [ ] **Step 6: Native proof** (when the phone is free, cool and charging; ask first if a build of the user's is running)

Run (from the worktree): `native sh -c 'cmake --preset termux-tests && cmake --build --preset termux-tests && ctest --preset termux-tests && cmake --preset termux && cmake --build --preset termux'`
Expected: every test passes and the program builds. Do not install it.

- [ ] **Step 7: Commit, CLAUDE.md, main**

Update maestro's `CLAUDE.md` (the colors live in owl-stl's `owl::term::print`; the port and how to raise its `REF`: owl-stl's `CLAUDE.md`). Commit on the branch; push it to main only with step 6 green on that exact commit (`git push origin claude/owl-term-print:main`, a fast-forward).

```bash
git add ports vcpkg.json CMakePresets.json CMakeLists.txt src/ui tests/test_messageline.cpp CLAUDE.md
git commit -m "As cores e a linha vêm do owl::term::print, pelo port do owl-stl"
```

# owl::term: maestro's terminal interface as an owl-stl library

Approved by the user on 2026-12-12 ("no owl-stl mesmo, pode seguir tudo
que você tá fazendo aqui vai para esse repositório os outros só vão usar os
templates").

## Intent

maestro-build grew a terminal interface of its own: colors on a terminal
stream through termcolor, a line drawn in the colors of its parts, and FTXUI
windows (pages, modals, lists, a scrolling log, a shell with a side menu and
tabs) in the Vulkanic Ashes look. About half of `src/ui/` is not about
building an APK at all. The user wants that half to become a template library
in owl-stl, so the next terminal apps (the terminal, the text editor and the
IDE named in owl-stl's CLAUDE.md) start with maestro's look and widgets
instead of copying code. The library lives in owl-stl; the other projects
only use it.

The user's words, 2026-12-12: "lá tem bastante código principalmente de
interface que pode virar uma biblioteca de template", "principalmente as
cores, as cores elas usam o termcolor mas tem bastante código original
também", "baixa o termcolor pelo vcpkg e deixa os créditos", "e ftxui
também", "coloca em owl::term::ui e term::print", "e ::print::color".

## Goals

- `owl::term::print::color`: colors for a terminal stream, over termcolor.
- `owl::term::print`: text drawn in colors on a terminal stream (the line in
  rows of the terminal's width, each piece in its part's colors).
- `owl::term::ui`: the FTXUI widgets and their look.
- termcolor and FTXUI come from vcpkg as dependencies, never copied; their
  credits (licenses, authors) ship with owl-stl.
- maestro uses the library through vcpkg, and its screens and output look the
  same as before.

## Non-goals

- Changing maestro's look or behavior.
- Moving maestro's own parts: the build screens (`BuildView`, `BuildPage`,
  `BuildConfigPage`, `CustomBuildModal`), the main menu (`MainMenu`,
  `SelfPage`, `HelpPage`, `menu.cpp`, `WelcomePage`), the options' menu
  model (`MenuModel`, tied to maestro's `Options`), the build log's reading
  (`LineColor::split`, the `LinePart` of a build line), `DocsControl`, the
  snake game and `Ui`.
- Tests and CI inside owl-stl: the tests stay where the code is used (as the
  fileinfo tests live in the OwlView).
- Replacing `std::function` at FTXUI's boundary (FTXUI's own callbacks are
  `std::function`; HDelegate can come later where a callback is ours alone).

## Anti-goals

- The header-only core `owl::owl` pulling termcolor or FTXUI.
- maestro pulling FFmpeg, TagLib or Exiv2 because it wants owl-stl.
- An ABI change of a port maestro already builds (a different feature set of
  ftxui or termcolor would rebuild them).

## Constraints

- owl-stl rules (its CLAUDE.md): C++23, Google style, every file starts with
  the SPDX line, code and docs in English, each file includes the std headers
  it uses (no PCH), Javadoc comments, a user's request quoted with its date
  and words. The version is the package's and the port's.
- `~/CLAUDE.md`: a C/C++ task ends with a committed Google `.clang-format`
  (owl-stl has none yet: added first, the project reformatted in a commit of
  its own), clean `clang-format --dry-run --Werror` and a clean clangd.
- maestro rule 7: maestro's main only with a green native
  `native maestro self test` of the exact commit. Heavy builds natively, one
  at a time, `-j 3`. maestro's main checkout holds uncommitted work from
  2026-12-10: the maestro side is done in a worktree off origin/main.
- termcolor's vcpkg port installs its CMake package one folder too deep
  (`share/termcolor/termcolor/`), so maestro finds the header with
  `find_path(termcolor/termcolor.hpp)`; owl-stl and its installed config do
  the same.
- indicators ships its own copy of termcolor with the same include guard
  (maestro's PCH comment): whichever header comes first wins.

## Approaches

1. **A part of owl-stl, optional (picked by the user).** Like `fileinfo`:
   targets off by default, a port feature, one repository and one `REF` for
   every consumer. The core stays dependency-free. The namespace is
   `owl::term`, not `stl`.
2. A repository of its own (`owl-term`): isolated, but one more port and one
   more `REF`/`SHA512` to keep in step in each app.
3. Leave it in maestro as a subfolder library: no reuse until moved anyway.

## Design

### Targets and package

- `owl::term-print` (INTERFACE, header-only): `owl::term::print` and
  `owl::term::print::color`. Depends on termcolor. Option `OWL_TERM`.
- `owl::term-ui` (STATIC): `owl::term::ui`. Depends on `term-print` and
  FTXUI (`ftxui::screen`, `ftxui::dom`, `ftxui::component`). Same option.
- Port feature `term` with dependencies `termcolor` and `ftxui` (the features
  maestro already asks for: none beyond the defaults it uses).
- `owl-config.cmake` finds termcolor (by `find_path`) and FTXUI again
  when the package was built with `OWL_TERM`.
- Headers under `include/owl/term/...` (`print/color/`, `print/`, `ui/`),
  sources under `src/term/ui/`, guards `OWL_TERM_<PATH>_H`.
- `NOTICE` at the repository's root: termcolor (BSD-3-Clause, Ihor
  Kalnytskyi) and FTXUI (MIT, Arthur Sonzogni), with their license texts.
- Version 0.5.0.

### owl::term::print::color

From `palette.h` and `messageline.h`, made generic:

- `Rgb`, `Named` (the sixteen a terminal names, its theme's), `NamedRgb`,
  `Weight` (bold, underline, a named color).
- `Paint` and `Ink<r, g, b>` / `Paper<r, g, b>`: termcolor's 24-bit
  functions are templates (the color is in the escape), so a constexpr table
  of colors becomes code at compile time.
- `GradientStop` and a constexpr gradient (maestro's heat: green at 0, amber,
  wine, red from 15 min), `light(Rgb)` (which text reads on a background).
- `Theme`: the interface's faces (maestro's `UiTones`: frames, titles,
  buttons, menu, tabs, floor, keys), with `kVulkanicAshes` as the default
  constexpr theme.

### owl::term::print

From `messageline.h/.cpp` and `linecolor.cpp`:

- `Piece<Part>`, `Row<Part>` and `Layout`: a line's pieces split into rows
  for a terminal's width, the continuation rows indented.
- The `Look` concept, generic over the user's part enum and the line's
  context (maestro's context is its line kind and the seconds it took):
  `Look::put(out, part, context)` and `Look::end(out)`.
- `PlainLook` (no colors: off a terminal, tests) and `TermLook<Palette>`
  (the palette maps a part and a context to ink, paper and weight).
- `Line<Look>`: draws the rows, ending the colors before each newline (a
  scrolling terminal fills the new row with the background in use).
- `is_terminal()`: `isatty` / `_isatty`.

maestro keeps its `LinePart`, its `LineColor` (the build log's format and
kinds) and its palette table on top of these.

### owl::term::ui

From the files of the same names:

- `ScreenLook<Theme>`: the theme on FTXUI (frame, title, button, floor,
  menu item, tab, keys, rule, hint) and `color(Rgb)`.
- `Keys` (the key enum and tables), `FrameClock` and `Tween`,
  `ScreenLayout` (portrait and landscape).
- `Page`; `ScrollPage`, `Scroller`, `TextPage`, `LogPage`; `ListPage`,
  `SubMenu`; `Modal`, `MessageModal`, `ConfirmModal`, `TextModal`,
  `ExitModal`.
- `Shell<Result>`: the side menu, tabs and modals; `run()` returns what the
  app's menu decided (maestro's `MenuAction`).
- Thread-safety annotations (`OWL_TERM_GUARDED_BY`, `OWL_TERM_EXCLUDES`,
  `OWL_TERM_REQUIRES`...) in a header of the library, in place of maestro's
  `MAESTRO_*` ones; `Overloaded` comes along where it is used.
- **A face per window** (the user, 2026-12-12: "cria um método para mudar
  a fonte ou tamanho em uma linha e janela específica", "eu quero que o
  menu do maestro tenha uma fonte e um tamanho e a janela de log outra
  fonte e outro tamanho", "o maestro já é praticamente outra janela com as
  próprias regras"). A terminal program cannot change the font: the
  terminal owns it, for the whole screen (Termux's `~/.termux/font.ttf`
  and pinch zoom; Windows' `SetCurrentConsoleFontEx` and xterm's OSC 50 are
  whole-window too). So each window (a `Page`, a menu, a line kind) gets a
  face, as Emacs does: a style (bold, italic, dim, underline), a letter set
  where wanted (Unicode's mathematical letters look like another font, but
  break copying and search), and a scale: 1 as the terminal draws, 2 or 3 as
  letters drawn with block characters (`▀▄█`) in any terminal, Termux
  included; where the terminal can size text itself (kitty's text-sizing
  protocol; DEC double-width and double-height lines in xterm, Konsole and
  Windows Terminal), the real size in place of the blocks. maestro's menu
  at scale 2 and its log at 1 is the first use. Only an app that draws its
  own pixels (the terminal the user plans) gets a real font per window.

### maestro

- An overlay port `ports/owl-stl` (the one owl-stl's CMakeLists comment
  already announces) with the feature `term`; `find_package(owl CONFIG
  REQUIRED)` and `owl::term-ui`.
- The moved files leave `src/ui/`; maestro's own code includes
  `owl/term/...`. Its existing tests (`test_messageline`, `test_screenlook`,
  `test_frameclock`, `test_menu`, `test_sidemenu`, `test_ui`,
  `test_buildlayout`, `test_linecolor`...) keep covering the moved code
  through the library, unchanged in what they check.

## Left to the builder

- Exact names inside each namespace where maestro's were tied to the build
  (`LinePiece` → `Piece`, `UiTones` → `Theme`...), as long as the namespaces
  above hold.
- The order of the moves, as long as maestro builds and its tests pass at
  each step that reaches its main.
- Whether a moved class keeps an empty base (maestro's `MaestroBase`): it
  does not, in the library.

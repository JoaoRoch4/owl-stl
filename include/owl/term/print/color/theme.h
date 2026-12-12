// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_TERM_PRINT_COLOR_THEME_H
#define OWL_TERM_PRINT_COLOR_THEME_H

#include <array>
#include <cstddef>
#include <string_view>

#include "owl/term/print/color/rgb.h"

namespace owl::term::print::color {

/**
 * The faces of an interface, all 24-bit (the user, 2026-12-10: "faz umas
 * cores distinguindo a interface, tipo como o Emacs faz", "com um tema
 * escuro parecido com o Vulkan Ashes", "umas cor meio neon, retrô"). Each
 * part of the interface is a face of its own, as in Emacs, over the
 * theme's own background (back; until 2026-12-12 the terminal's showed).
 */
struct Theme {
  std::string_view id;   /**< Its name in a settings file: "ashes". */
  std::string_view name; /**< Its name on screen: "Vulkanic Ashes". */
  Rgb frame_focused;     /**< The border of the window with the keys. */
  Rgb frame_idle;        /**< The other windows' borders. */
  Rgb title;             /**< A window's title. */
  Rgb title_back;        /**< A window's title, when it has the keys. */
  Rgb button_text;       /**< A button's label. */
  Rgb button_back;       /**< A button. */
  Rgb button_focus;      /**< The button the keys are on: its background. */
  Rgb button_focus_text; /**< The button the keys are on: its label. */
  Rgb button_on;         /**< A button that is on (Lock, following the end). */
  Rgb button_on_text;    /**< A button that is on: its label. */
  Rgb menu_text;         /**< A menu's item. */
  Rgb menu_back;         /**< A menu's item: its bar. */
  Rgb menu_pick;         /**< The item the keys are on: its label. */
  Rgb menu_pick_back;    /**< The item the keys are on: its bar. */
  Rgb tab_text;          /**< A tab's title, not the open one. */
  Rgb tab_open;          /**< The open tab's title. */
  Rgb tab_keyed;         /**< The open tab's title, when it has the keys. */
  Rgb tab_keyed_back;    /**< ...and its background. */
  Rgb floor_text;        /**< The floor's text (the mode line). */
  Rgb floor_back;        /**< The floor's background. */
  Rgb key;               /**< A key in the status line (the echo area). */
  Rgb hint;              /**< Hints and the status line's words. */
  Rgb rule;              /**< The lines between the parts. */
  /**
   * The text on the background, where a part has no face of its own (the
   * user, 2026-12-12: "clareia o texto apagado da tela de boas-vindas").
   */
  Rgb text;
  /**
   * The background under everything, so the terminal's own shows nowhere
   * (the user, 2026-12-12: "desenha o fundo tbm por deixar o do termux
   * buga"; first PowerShell's blue, "tipo o do powershell 7", then "faz um
   * roxo escuro de fundo").
   */
  Rgb back;
  /**
   * Whether back is drawn: false leaves the terminal's own background, and a
   * printed line its named colors, which follow the terminal's theme.
   */
  bool paints_back = true;
};

/**
 * maestro's theme: the bars and buttons on the Ashes greys (ash-300
 * #252525, ash-400 #313131, ash-600 #4a4a4a, the dim text #9a9a9a and
 * #bbbbbb) and the Vulkan tones (navy #1d2d46, deep #2d3b6a, indigo
 * #384589, plum #47366d, violet #5a4485, mist #dde2f4), the OwlView's
 * palette (its src/presentation/style/colors.cpp); what has the keys in the
 * retro neon (cyan #05d9e8, pink #ff2a6d, violet #b967ff, yellow #fffb96).
 * The background is a soft dark purple, #261b3a, under the plum and violet
 * tones; the text on it the Vulkan mist, #dde2f4.
 */
inline constexpr Theme kVulkanicAshes{
    .id = "ashes",
    .name = "Vulkanic Ashes",
    .frame_focused = {.r = 0x05, .g = 0xd9, .b = 0xe8},
    .frame_idle = {.r = 0x4a, .g = 0x4a, .b = 0x4a},
    .title = {.r = 0xff, .g = 0x2a, .b = 0x6d},
    .title_back = {.r = 0x2d, .g = 0x3b, .b = 0x6a},
    .button_text = {.r = 0xdd, .g = 0xe2, .b = 0xf4},
    .button_back = {.r = 0x31, .g = 0x31, .b = 0x31},
    .button_focus = {.r = 0x38, .g = 0x45, .b = 0x89},
    .button_focus_text = {.r = 0x05, .g = 0xd9, .b = 0xe8},
    .button_on = {.r = 0x47, .g = 0x36, .b = 0x6d},
    .button_on_text = {.r = 0xff, .g = 0x2a, .b = 0x6d},
    .menu_text = {.r = 0xbb, .g = 0xbb, .b = 0xbb},
    .menu_back = {.r = 0x25, .g = 0x25, .b = 0x25},
    .menu_pick = {.r = 0x05, .g = 0xd9, .b = 0xe8},
    .menu_pick_back = {.r = 0x2d, .g = 0x3b, .b = 0x6a},
    .tab_text = {.r = 0x9a, .g = 0x9a, .b = 0x9a},
    .tab_open = {.r = 0xff, .g = 0x2a, .b = 0x6d},
    .tab_keyed = {.r = 0xff, .g = 0xff, .b = 0xff},
    .tab_keyed_back = {.r = 0x5a, .g = 0x44, .b = 0x85},
    .floor_text = {.r = 0xdd, .g = 0xe2, .b = 0xf4},
    .floor_back = {.r = 0x1d, .g = 0x2d, .b = 0x46},
    .key = {.r = 0xb9, .g = 0x67, .b = 0xff},
    .hint = {.r = 0x9a, .g = 0x9a, .b = 0x9a},
    .rule = {.r = 0x3e, .g = 0x3e, .b = 0x3e},
    .text = {.r = 0xdd, .g = 0xe2, .b = 0xf4},
    .back = {.r = 0x26, .g = 0x1b, .b = 0x3a},
};

/** PowerShell's console: its blue (#012456), its light text and yellow, and
 * blues for the bars (the user, 2026-12-12: "tipo o do powershell 7"). */
inline constexpr Theme kPowerShell{
    .id = "powershell",
    .name = "PowerShell",
    .frame_focused = {.r = 0x3a, .g = 0x96, .b = 0xdd},
    .frame_idle = {.r = 0x4a, .g = 0x6a, .b = 0x9a},
    .title = {.r = 0xf9, .g = 0xf1, .b = 0xa5},
    .title_back = {.r = 0x0b, .g = 0x3a, .b = 0x7a},
    .button_text = {.r = 0xee, .g = 0xed, .b = 0xf0},
    .button_back = {.r = 0x0b, .g = 0x35, .b = 0x6e},
    .button_focus = {.r = 0x3a, .g = 0x96, .b = 0xdd},
    .button_focus_text = {.r = 0x01, .g = 0x24, .b = 0x56},
    .button_on = {.r = 0x88, .g = 0x17, .b = 0x98},
    .button_on_text = {.r = 0xf9, .g = 0xf1, .b = 0xa5},
    .menu_text = {.r = 0xcc, .g = 0xcc, .b = 0xcc},
    .menu_back = {.r = 0x0b, .g = 0x30, .b = 0x66},
    .menu_pick = {.r = 0xf9, .g = 0xf1, .b = 0xa5},
    .menu_pick_back = {.r = 0x1f, .g = 0x55, .b = 0x9e},
    .tab_text = {.r = 0x99, .g = 0xa8, .b = 0xc4},
    .tab_open = {.r = 0xf9, .g = 0xf1, .b = 0xa5},
    .tab_keyed = {.r = 0xff, .g = 0xff, .b = 0xff},
    .tab_keyed_back = {.r = 0x1f, .g = 0x55, .b = 0x9e},
    .floor_text = {.r = 0xee, .g = 0xed, .b = 0xf0},
    .floor_back = {.r = 0x00, .g = 0x1a, .b = 0x40},
    .key = {.r = 0x61, .g = 0xd6, .b = 0xd6},
    .hint = {.r = 0x99, .g = 0xa8, .b = 0xc4},
    .rule = {.r = 0x2a, .g = 0x4a, .b = 0x7a},
    .text = {.r = 0xee, .g = 0xed, .b = 0xf0},
    .back = {.r = 0x01, .g = 0x24, .b = 0x56},
};

/** Ubuntu's terminal: the aubergine (#300a24), white text and Ubuntu's orange
 * (#e95420) where the keys are (the user, 2026-12-12: "faz um igual do
 * ubuntu"). */
inline constexpr Theme kUbuntu{
    .id = "ubuntu",
    .name = "Ubuntu",
    .frame_focused = {.r = 0xe9, .g = 0x54, .b = 0x20},
    .frame_idle = {.r = 0x5e, .g = 0x27, .b = 0x50},
    .title = {.r = 0xe9, .g = 0x54, .b = 0x20},
    .title_back = {.r = 0x5e, .g = 0x27, .b = 0x50},
    .button_text = {.r = 0xff, .g = 0xff, .b = 0xff},
    .button_back = {.r = 0x4a, .g = 0x1a, .b = 0x3d},
    .button_focus = {.r = 0xe9, .g = 0x54, .b = 0x20},
    .button_focus_text = {.r = 0xff, .g = 0xff, .b = 0xff},
    .button_on = {.r = 0x77, .g = 0x21, .b = 0x6f},
    .button_on_text = {.r = 0xff, .g = 0xff, .b = 0xff},
    .menu_text = {.r = 0xd0, .g = 0xc8, .b = 0xcc},
    .menu_back = {.r = 0x3d, .g = 0x10, .b = 0x31},
    .menu_pick = {.r = 0xff, .g = 0xff, .b = 0xff},
    .menu_pick_back = {.r = 0xe9, .g = 0x54, .b = 0x20},
    .tab_text = {.r = 0xae, .g = 0xa7, .b = 0x9f},
    .tab_open = {.r = 0xe9, .g = 0x54, .b = 0x20},
    .tab_keyed = {.r = 0xff, .g = 0xff, .b = 0xff},
    .tab_keyed_back = {.r = 0x77, .g = 0x21, .b = 0x6f},
    .floor_text = {.r = 0xff, .g = 0xff, .b = 0xff},
    .floor_back = {.r = 0x2c, .g = 0x00, .b = 0x1e},
    .key = {.r = 0xe9, .g = 0x54, .b = 0x20},
    .hint = {.r = 0xae, .g = 0xa7, .b = 0x9f},
    .rule = {.r = 0x5e, .g = 0x27, .b = 0x50},
    .text = {.r = 0xff, .g = 0xff, .b = 0xff},
    .back = {.r = 0x30, .g = 0x0a, .b = 0x24},
};

/** The Ashes faces over the terminal's own background, as maestro was before
 * 2026-12-12 (Termux's black). */
inline constexpr Theme kTermux{
    .id = "termux",
    .name = "Termux",
    .frame_focused = {.r = 0x05, .g = 0xd9, .b = 0xe8},
    .frame_idle = {.r = 0x4a, .g = 0x4a, .b = 0x4a},
    .title = {.r = 0xff, .g = 0x2a, .b = 0x6d},
    .title_back = {.r = 0x2d, .g = 0x3b, .b = 0x6a},
    .button_text = {.r = 0xdd, .g = 0xe2, .b = 0xf4},
    .button_back = {.r = 0x31, .g = 0x31, .b = 0x31},
    .button_focus = {.r = 0x38, .g = 0x45, .b = 0x89},
    .button_focus_text = {.r = 0x05, .g = 0xd9, .b = 0xe8},
    .button_on = {.r = 0x47, .g = 0x36, .b = 0x6d},
    .button_on_text = {.r = 0xff, .g = 0x2a, .b = 0x6d},
    .menu_text = {.r = 0xbb, .g = 0xbb, .b = 0xbb},
    .menu_back = {.r = 0x25, .g = 0x25, .b = 0x25},
    .menu_pick = {.r = 0x05, .g = 0xd9, .b = 0xe8},
    .menu_pick_back = {.r = 0x2d, .g = 0x3b, .b = 0x6a},
    .tab_text = {.r = 0x9a, .g = 0x9a, .b = 0x9a},
    .tab_open = {.r = 0xff, .g = 0x2a, .b = 0x6d},
    .tab_keyed = {.r = 0xff, .g = 0xff, .b = 0xff},
    .tab_keyed_back = {.r = 0x5a, .g = 0x44, .b = 0x85},
    .floor_text = {.r = 0xdd, .g = 0xe2, .b = 0xf4},
    .floor_back = {.r = 0x1d, .g = 0x2d, .b = 0x46},
    .key = {.r = 0xb9, .g = 0x67, .b = 0xff},
    .hint = {.r = 0x9a, .g = 0x9a, .b = 0x9a},
    .rule = {.r = 0x3e, .g = 0x3e, .b = 0x3e},
    .text = {.r = 0xdd, .g = 0xe2, .b = 0xf4},
    .back = {.r = 0x26, .g = 0x1b, .b = 0x3a},
    .paints_back = false,
};

/** A light theme, for the day: a warm paper (#f4f1ea), dark text, blue where
 * the keys are. */
inline constexpr Theme kLight{
    .id = "light",
    .name = "Light",
    .frame_focused = {.r = 0x00, .g = 0x7a, .b = 0xcc},
    .frame_idle = {.r = 0xb0, .g = 0xb0, .b = 0xb0},
    .title = {.r = 0xc0, .g = 0x1c, .b = 0x5a},
    .title_back = {.r = 0xdd, .g = 0xe6, .b = 0xf4},
    .button_text = {.r = 0x1e, .g = 0x1e, .b = 0x24},
    .button_back = {.r = 0xe2, .g = 0xde, .b = 0xd4},
    .button_focus = {.r = 0x00, .g = 0x7a, .b = 0xcc},
    .button_focus_text = {.r = 0xff, .g = 0xff, .b = 0xff},
    .button_on = {.r = 0xe8, .g = 0xd8, .b = 0xf4},
    .button_on_text = {.r = 0x6a, .g = 0x1b, .b = 0x9a},
    .menu_text = {.r = 0x33, .g = 0x33, .b = 0x33},
    .menu_back = {.r = 0xe8, .g = 0xe4, .b = 0xda},
    .menu_pick = {.r = 0xff, .g = 0xff, .b = 0xff},
    .menu_pick_back = {.r = 0x00, .g = 0x7a, .b = 0xcc},
    .tab_text = {.r = 0x77, .g = 0x77, .b = 0x77},
    .tab_open = {.r = 0xc0, .g = 0x1c, .b = 0x5a},
    .tab_keyed = {.r = 0xff, .g = 0xff, .b = 0xff},
    .tab_keyed_back = {.r = 0x6a, .g = 0x1b, .b = 0x9a},
    .floor_text = {.r = 0x1e, .g = 0x1e, .b = 0x24},
    .floor_back = {.r = 0xdd, .g = 0xe6, .b = 0xf4},
    .key = {.r = 0x6a, .g = 0x1b, .b = 0x9a},
    .hint = {.r = 0x6b, .g = 0x6b, .b = 0x6b},
    .rule = {.r = 0xcc, .g = 0xc8, .b = 0xbe},
    .text = {.r = 0x1e, .g = 0x1e, .b = 0x24},
    .back = {.r = 0xf4, .g = 0xf1, .b = 0xea},
};

/**
 * Every theme, the default first: what a settings screen lists and a
 * settings file names by id (the user, 2026-12-12: "faz essa lista e possa
 * ser possivel mudar de tema em runtime").
 */
inline constexpr auto kThemes = std::to_array<Theme>(
    {kVulkanicAshes, kPowerShell, kUbuntu, kTermux, kLight});

/** The theme called id in kThemes; the default (0) for an unknown one. */
constexpr std::size_t theme_index(std::string_view id) {
  for (std::size_t i = 0; i < kThemes.size(); ++i) {
    if (kThemes[i].id == id) return i;
  }
  return 0;
}

}  // namespace owl::term::print::color

#endif  // OWL_TERM_PRINT_COLOR_THEME_H

// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_TERM_PRINT_COLOR_THEME_H
#define OWL_TERM_PRINT_COLOR_THEME_H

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

}  // namespace owl::term::print::color

#endif  // OWL_TERM_PRINT_COLOR_THEME_H

// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_TERM_PRINT_TERMINAL_H
#define OWL_TERM_PRINT_TERMINAL_H

namespace owl::term::print {

/**
 * Whether stdout gets colors: a terminal, and no NO_COLOR
 * (https://no-color.org: set to anything, even empty, turns them off). Without
 * them a program writes its lines as they are.
 */
bool colors_wanted();

}  // namespace owl::term::print

#endif  // OWL_TERM_PRINT_TERMINAL_H

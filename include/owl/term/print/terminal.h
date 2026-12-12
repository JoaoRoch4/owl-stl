// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_TERM_PRINT_TERMINAL_H
#define OWL_TERM_PRINT_TERMINAL_H

#include <cstdlib>

#ifdef _WIN32
#include <io.h>

#include <cstdio>
#else
#include <unistd.h>
#endif

namespace owl::term::print {

/**
 * Whether stdout gets colors: a terminal, and no NO_COLOR
 * (https://no-color.org: set to anything, even empty, turns them off). Without
 * them a program writes its lines as they are.
 */
inline bool colors_wanted() {
  if (std::getenv("NO_COLOR") != nullptr) return false;
#ifdef _WIN32
  return _isatty(_fileno(stdout)) != 0;
#else
  return isatty(STDOUT_FILENO) == 1;
#endif
}

}  // namespace owl::term::print

#endif  // OWL_TERM_PRINT_TERMINAL_H

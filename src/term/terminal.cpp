// SPDX-License-Identifier: BSD-3-Clause
// Whether the terminal takes colors (owl/term/print/terminal.h).
#include "owl/term/print/terminal.h"

#include <cstdlib>

#ifdef _WIN32
#include <io.h>

#include <cstdio>
#else
#include <unistd.h>
#endif

namespace owl::term::print {

bool colors_wanted() {
  if (std::getenv("NO_COLOR") != nullptr) return false;
#ifdef _WIN32
  return _isatty(_fileno(stdout)) != 0;
#else
  return isatty(STDOUT_FILENO) == 1;
#endif
}

}  // namespace owl::term::print

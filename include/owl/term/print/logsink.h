// SPDX-License-Identifier: BSD-3-Clause
#ifndef OWL_TERM_PRINT_LOGSINK_H
#define OWL_TERM_PRINT_LOGSINK_H

#include <ostream>

#include "owl/log/level.h"
#include "owl/log/logger.h"

/**
 * owl::log's colored sink, on termcolor (the user, 2026-12-12: "e
 * colorido", "usa o termcolor pro windows"): termcolor's named colors, not
 * 24-bit ones, because on Windows' console API, termcolor's default there,
 * only the named ones are drawn.
 */
namespace owl::term::print {

/** A level's color: trace grey, debug cyan, info green, warning and error
 * bold yellow and bold red. */
std::ostream& tint(std::ostream& out, owl::log::Level level);

/**
 * One record on out, "level file:line message", as owl::log::write_stderr()
 * writes it. When the record asks for colors (the Logger decided, by its
 * Colors and the terminal), the level in its color, the location grey,
 * and a warning's or an error's message in its color too; termcolor is
 * told to color out even when it isn't a terminal, since the Logger
 * already chose.
 */
void put_log(std::ostream& out, const owl::log::Record& record);

/** The colored sink for a Logger: put_log() on standard error. */
void write_log(const owl::log::Record& record);

}  // namespace owl::term::print

#endif  // OWL_TERM_PRINT_LOGSINK_H

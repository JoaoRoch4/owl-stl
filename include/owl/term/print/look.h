// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_TERM_PRINT_LOOK_H
#define OWL_TERM_PRINT_LOOK_H

#include <cstddef>
#include <ostream>
#include <string>

namespace owl::term::print {

/**
 * What a look gives a Line: put() writes the colors of a part, in a line's
 * context (its kind, how long it took...), before the part's text; end()
 * takes them away after it. lead() writes the n columns before a row's
 * pieces (its indent) and trail() the n after them, up to the terminal's
 * last column, in the line's background.
 */
template <class L, class Part, class Context>
concept Look = requires(std::ostream& out, Part part, const Context& context,
                        std::size_t n) {
  L::put(out, part, context);
  L::end(out);
  L::lead(out, context, n);
  L::trail(out, context, n);
};

/** No colors: off a terminal, and the tests' screens. */
template <class Part, class Context>
struct PlainLook {
  static void put(std::ostream& /*out*/, Part /*part*/,
                  const Context& /*context*/) {}
  static void end(std::ostream& /*out*/) {}
  /** The indent, as spaces. */
  static void lead(std::ostream& out, const Context& /*context*/,
                   std::size_t n) {
    out << std::string(n, ' ');
  }
  /** Nothing: no background to carry to the row's end. */
  static void trail(std::ostream& /*out*/, const Context& /*context*/,
                    std::size_t /*n*/) {}
};

}  // namespace owl::term::print

#endif  // OWL_TERM_PRINT_LOOK_H

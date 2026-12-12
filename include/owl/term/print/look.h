// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_TERM_PRINT_LOOK_H
#define OWL_TERM_PRINT_LOOK_H

#include <ostream>

namespace owl::term::print {

/**
 * What a look gives a Line: put() writes the colors of a part, in a line's
 * context (its kind, how long it took...), before the part's text; end()
 * takes them away after it.
 */
template <class L, class Part, class Context>
concept Look = requires(std::ostream& out, Part part, const Context& context) {
  L::put(out, part, context);
  L::end(out);
};

/** No colors: off a terminal, and the tests' screens. */
template <class Part, class Context>
struct PlainLook {
  static void put(std::ostream& /*out*/, Part /*part*/,
                  const Context& /*context*/) {}
  static void end(std::ostream& /*out*/) {}
};

}  // namespace owl::term::print

#endif  // OWL_TERM_PRINT_LOOK_H

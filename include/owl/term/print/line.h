// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_TERM_PRINT_LINE_H
#define OWL_TERM_PRINT_LINE_H

#include <cstddef>
#include <ostream>
#include <utility>
#include <vector>

#include "owl/term/print/layout.h"
#include "owl/term/print/look.h"

namespace owl::term::print {

/**
 * A line drawn (maestro's MessageLine, the user, 2026-12-09: "cria um classe
 * template para desenhar a linha com todoas esas mudanças"): its pieces in
 * the rows Layout makes for the terminal's width, each in L's colors for
 * its part and the line's context. Each row is a band the terminal's width:
 * the indent and the columns after the pieces in the line's background (L's
 * lead() and trail()). The colors end before each newline: a terminal that
 * scrolls fills the new row with the background in use. L is
 * the policy: a TermLook on a terminal, PlainLook off one, and whatever the
 * windows to come want.
 */
template <class Part, class Context, Look<Part, Context> L>
class Line {
 public:
  /** A line of pieces, in context. */
  Line(Pieces<Part> pieces, Context context)
      : pieces_(std::move(pieces)), context_(std::move(context)) {}

  /** The line out to out on a terminal columns wide: its rows. */
  std::size_t draw(std::ostream& out, std::size_t columns) const {
    const std::vector<Row<Part>> rows = Layout::split(pieces_, columns);
    for (const Row<Part>& row : rows) {
      std::size_t used = 0;
      if (row.indented) {
        used = Layout::indent(columns).size();
        if (used > 0) L::lead(out, context_, used);
      }
      for (const Piece<Part>& piece : row.pieces) {
        L::put(out, piece.part, context_);
        out << piece.text;
        L::end(out);
        used += Layout::width(piece.text);
      }
      // Up to the last column, which Layout leaves empty: trail()'s erase
      // paints it, and no glyph there makes the terminal wrap.
      L::trail(out, context_, columns > used + 1 ? columns - 1 - used : 0);
      out << '\n';
    }
    return rows.size();
  }

 private:
  Pieces<Part> pieces_;
  Context context_;
};

}  // namespace owl::term::print

#endif  // OWL_TERM_PRINT_LINE_H

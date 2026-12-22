// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_TERM_PRINT_LAYOUT_H
#define OWL_TERM_PRINT_LAYOUT_H

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

/**
 * @file
 * How a line of parts takes a terminal's rows (from maestro-build's
 * src/ui/messageline.h, where it was LineLayout). Part is the user's enum
 * of a line's parts: a number, a phase, a time, the text...
 */

namespace owl::term::print {

/** A part of a line and its text. */
template <class Part>
struct Piece {
  Part part{};      /**< Which part. */
  std::string text; /**< Its text. */
  bool operator==(const Piece&) const = default;
};

/** A line, piece by piece. */
template <class Part>
using Pieces = std::vector<Piece<Part>>;

/** A row of a line on the terminal: its pieces, behind the indent or not. */
template <class Part>
struct Row {
  bool indented = false; /**< A row that goes on: Layout::indent(). */
  Pieces<Part> pieces;   /**< Its pieces, none empty. */
  bool operator==(const Row&) const = default;
};

/** How a line takes the terminal's rows. */
class Layout {
 public:
  /**
   * What comes before each row of a line after its first (the user,
   * 2026-12-09: "da um tab na quebra de linha sucessivamente"), so a row
   * that goes on is never taken for a new line.
   */
  static constexpr std::string_view kIndent = "    ";

  /** kIndent on a terminal columns wide; none where it would leave no room. */
  static std::string_view indent(std::size_t columns);

  /**
   * text in rows for a terminal columns wide: one column short of the width
   * (a character in the last one makes some terminals wrap at once), the
   * rows after the first kIndent shorter; a UTF-8 character is never split.
   * An empty text is one row.
   */
  static std::vector<std::string> wrap(std::string_view text,
                                       std::size_t columns);

  /** text's columns: one per UTF-8 character, as wrap() counts them. */
  static std::size_t width(std::string_view text);

  /** How many rows wrap() makes of text. */
  static std::size_t rows(std::string_view text, std::size_t columns);

  /** The pieces' texts, one after another. */
  template <class Part>
  static std::string joined(const Pieces<Part>& pieces) {
    std::string whole;
    for (const Piece<Part>& piece : pieces) whole += piece.text;
    return whole;
  }

  /**
   * pieces in wrap()'s rows: a piece that goes on in the next row is split
   * there. A terminal look and a window's draw the same rows.
   */
  template <class Part>
  static std::vector<Row<Part>> split(const Pieces<Part>& pieces,
                                      std::size_t columns) {
    const std::vector<std::string> rows = wrap(joined(pieces), columns);
    std::vector<Row<Part>> split(rows.size());
    // Where the rows are in the pieces: a piece can go on in the next row.
    std::size_t piece = 0;
    std::size_t inside = 0;
    for (std::size_t row = 0; row < rows.size(); ++row) {
      split[row].indented = row > 0;
      std::size_t rest = rows[row].size();
      while (rest > 0 && piece < pieces.size()) {
        const std::string& text = pieces[piece].text;
        if (inside == text.size()) {
          ++piece;
          inside = 0;
          continue;
        }
        const std::size_t taken = std::min(rest, text.size() - inside);
        split[row].pieces.push_back(
            {.part = pieces[piece].part, .text = text.substr(inside, taken)});
        rest -= taken;
        inside += taken;
      }
    }
    return split;
  }
};

}  // namespace owl::term::print

#endif  // OWL_TERM_PRINT_LAYOUT_H

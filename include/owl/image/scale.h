// SPDX-License-Identifier: BSD-3-Clause
// owl::image: shrinking pixels by area averaging, a row at a time.
#ifndef OWL_IMAGE_SCALE_H
#define OWL_IMAGE_SCALE_H

#include <cstddef>
#include <cstdint>
#include <vector>

#include "owl/image/image.h"

namespace owl::image {

/**
 * Scales RGBA rows from one size to another as they come, each output pixel
 * the average of the input area it covers (a growing axis picks the nearest
 * pixel). Rows go in top to bottom by push(); a finished output row is
 * written at once, so at most a couple of output rows are being summed: a
 * decoder that reads by rows never needs the whole input.
 */
class RowScaler {
 public:
  RowScaler(Size in, Size out);

  /** The next input row (in.width RGBA pixels). */
  void push(const std::byte* row);

  /** Whether every input row went in. */
  [[nodiscard]] bool done() const { return next_in_ >= in_.height; }

  /** The bytes the scaler holds: its output and its sums. */
  [[nodiscard]] std::size_t bytes() const;

  /** The output; complete once done(). */
  [[nodiscard]] Pixels take() { return std::move(out_); }

 private:
  // One input pixel's share of an output pixel, in 1/65536.
  struct Tap {
    int out;
    int in;
    std::uint32_t weight;
  };

  static std::vector<Tap> taps(int in, int out);

  Size in_;
  Pixels out_;
  std::vector<Tap> columns_;             // By output column.
  std::vector<std::size_t> column_tap_;  // Where each column's taps start.
  std::vector<Tap> rows_;                // By input row.
  std::vector<int> last_in_;  // The last input row each output row needs.
  std::vector<std::size_t> row_tap_;  // Where each input row's taps start.
  std::vector<std::uint16_t> line_;   // An input row, scaled across (8.8).
  std::vector<std::uint32_t> sums_;   // Output rows being summed (rolling).
  int sum_rows_ = 0;                  // Rows of sums_.
  int next_in_ = 0;
};

/** pixels scaled to size, as a RowScaler does. */
[[nodiscard]] Pixels downscale(const Pixels& pixels, Size size);

}  // namespace owl::image

#endif  // OWL_IMAGE_SCALE_H

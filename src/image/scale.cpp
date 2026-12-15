// SPDX-License-Identifier: BSD-3-Clause
// owl::image: area-average scaling, a row at a time, in fixed point.
#include "owl/image/scale.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "owl/image/image.h"

namespace owl::image {

Pixels Pixels::make(Size size) {
  Pixels pixels;
  pixels.size = size;
  pixels.stride = static_cast<std::size_t>(std::max(size.width, 0)) * 4;
  pixels.data = std::make_unique_for_overwrite<std::byte[]>(
      pixels.stride * static_cast<std::size_t>(std::max(size.height, 0)));
  return pixels;
}

// Each output pixel covers in/out input pixels. In units of 1/out of an input
// pixel, input i spans [i·out, (i+1)·out) and output o spans [o·in,
// (o+1)·in); the overlap over in is input i's share of output o. The shares
// of an output sum to exactly 65536: the last one takes what rounding left.
std::vector<RowScaler::Tap> RowScaler::taps(int in, int out) {
  std::vector<Tap> taps;
  const std::int64_t n = in;
  const std::int64_t m = out;
  for (int o = 0; o < out; ++o) {
    const std::int64_t begin = o * n;
    const std::int64_t end = begin + n;
    std::uint32_t given = 0;
    const auto first = static_cast<int>(begin / m);
    const auto last = static_cast<int>((end - 1) / m);
    for (int i = first; i <= last; ++i) {
      const std::int64_t overlap =
          std::min(end, (i + 1) * m) - std::max(begin, i * m);
      std::uint32_t weight =
          i == last ? 65536 - given
                    : static_cast<std::uint32_t>(overlap * 65536 / n);
      given += weight;
      taps.push_back({o, i, weight});
    }
  }
  return taps;
}

RowScaler::RowScaler(Size in, Size out) : in_(in), out_(Pixels::make(out)) {
  const auto width = static_cast<std::size_t>(out.width);
  columns_ = taps(in.width, out.width);
  column_tap_.assign(width + 1, columns_.size());
  for (std::size_t t = columns_.size(); t-- > 0;) {
    column_tap_[static_cast<std::size_t>(columns_[t].out)] = t;
  }

  // The rows' taps, by input row, in the order the rows come.
  rows_ = taps(in.height, out.height);
  std::ranges::stable_sort(rows_, {}, &Tap::in);
  row_tap_.assign(static_cast<std::size_t>(in.height) + 1, rows_.size());
  for (std::size_t t = rows_.size(); t-- > 0;) {
    row_tap_[static_cast<std::size_t>(rows_[t].in)] = t;
  }
  last_in_.assign(static_cast<std::size_t>(out.height), 0);
  for (const Tap& tap : rows_) {
    auto& last = last_in_[static_cast<std::size_t>(tap.out)];
    last = std::max(last, tap.in);
  }

  // One input row touches at most out/in + 2 output rows at a time.
  sum_rows_ = std::min(out.height, out.height / std::max(in.height, 1) + 2);
  line_.assign(width * 4, 0);
  sums_.assign(width * 4 * static_cast<std::size_t>(sum_rows_), 0);
}

void RowScaler::push(const std::byte* row) {
  if (done() || out_.empty()) {
    ++next_in_;
    return;
  }
  const auto width = static_cast<std::size_t>(out_.size.width);
  // Across: each output column in 8.8 fixed point.
  for (std::size_t o = 0; o < width; ++o) {
    std::uint32_t sum[4] = {128, 128, 128, 128};
    for (std::size_t t = column_tap_[o]; t < column_tap_[o + 1]; ++t) {
      const Tap& tap = columns_[t];
      const std::byte* pixel = row + static_cast<std::size_t>(tap.in) * 4;
      for (std::size_t c = 0; c < 4; ++c) {
        sum[c] += std::to_integer<std::uint32_t>(pixel[c]) * tap.weight;
      }
    }
    for (std::size_t c = 0; c < 4; ++c) {
      line_[o * 4 + c] = static_cast<std::uint16_t>(sum[c] >> 8);
    }
  }

  // Down: the line's share of each output row it touches; a row whose last
  // input this was is written out and its sums cleared for the next.
  const auto in_row = static_cast<std::size_t>(next_in_);
  for (std::size_t t = row_tap_[in_row]; t < row_tap_[in_row + 1]; ++t) {
    const Tap& tap = rows_[t];
    const auto slot = static_cast<std::size_t>(tap.out % sum_rows_);
    std::uint32_t* sums = sums_.data() + slot * width * 4;
    for (std::size_t i = 0; i < width * 4; ++i) {
      sums[i] += line_[i] * tap.weight;
    }
    if (last_in_[static_cast<std::size_t>(tap.out)] == next_in_) {
      std::byte* out = out_.row(tap.out);
      for (std::size_t i = 0; i < width * 4; ++i) {
        // Rounded: 8.8 times 0.16 is 8.24.
        out[i] = static_cast<std::byte>(
            std::min<std::uint32_t>((sums[i] + (1u << 23)) >> 24, 255));
        sums[i] = 0;
      }
    }
  }
  ++next_in_;
}

std::size_t RowScaler::bytes() const {
  return out_.stride * static_cast<std::size_t>(std::max(out_.size.height, 0)) +
         sums_.size() * sizeof(std::uint32_t) +
         line_.size() * sizeof(std::uint16_t) +
         (columns_.size() + rows_.size()) * sizeof(Tap);
}

Pixels downscale(const Pixels& pixels, Size size) {
  RowScaler scaler(pixels.size, size);
  for (int y = 0; y < pixels.size.height; ++y) scaler.push(pixels.row(y));
  return scaler.take();
}

}  // namespace owl::image

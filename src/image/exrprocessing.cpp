// SPDX-License-Identifier: BSD-3-Clause
// owl::image: ExrProcessing, the numbers alone, with no library.
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "owl/image/exr.h"
#include "owl/image/image.h"

namespace owl::image {
namespace {

/** A half float's value, by IEEE 754's rule: 1 bit of sign, 5 and 10. */
constexpr float valueOf(ExrTex::Half half) {
  const std::uint32_t sign = (half & 0x8000U) << 16U;
  const std::uint32_t exponent = (half >> 10U) & 0x1FU;
  const std::uint32_t mantissa = half & 0x3FFU;
  if (exponent == 0) {
    const float small = static_cast<float>(mantissa) / 16777216.0F;  // 2^24
    return sign != 0 ? -small : small;
  }
  // Infinity and what is no number keep an exponent of ones.
  const std::uint32_t wide = exponent == 31 ? 255 : exponent + 112;
  return std::bit_cast<float>(sign | (wide << 23U) | (mantissa << 13U));
}
static_assert(valueOf(0x3C00) == 1.0F && valueOf(0xC000) == -2.0F);
static_assert(valueOf(0x3800) == 0.5F && valueOf(0x0001) == 0x1p-24F);

/** The half float nearest value; what is past the largest one is that one, and
 * what is no number, 0. */
constexpr ExrTex::Half halfOf(float value) {
  constexpr float kLargest = 65504;
  const std::uint32_t sign = value < 0 ? 0x8000U : 0U;
  const float size = value < 0 ? -value : value;
  if (!(size >= 0x1p-14F)) {  // Too small for an exponent of its own.
    const float small = size > 0 ? size : 0;
    return static_cast<ExrTex::Half>(
        sign | static_cast<std::uint32_t>((small * 16777216.0F) + 0.5F));
  }
  // Half of the last bit kept is added; a carry makes the next exponent.
  const auto bits =
      std::bit_cast<std::uint32_t>(std::min(size, kLargest)) + 0x1000U;
  return static_cast<ExrTex::Half>(sign | ((bits >> 13U) - (112U << 10U)));
}
static_assert(halfOf(1.0F) == 0x3C00 && halfOf(0.5F) == 0x3800);
static_assert(halfOf(0.0F) == 0 && halfOf(0x1p-24F) == 1);
static_assert(halfOf(0x1p-14F) == 0x0400 && halfOf(-2.0F) == 0xC000);
static_assert(halfOf(65504.0F) == 0x7BFF && halfOf(1e9F) == 0x7BFF);

float fromLight(float light) {
  return light <= 0.0031308F ? light * 12.92F
                             : (1.055F * std::pow(light, 1.0F / 2.4F)) - 0.055F;
}
float toLight(float code) {
  return code <= 0.04045F ? code / 12.92F
                          : std::pow((code + 0.055F) / 1.055F, 2.4F);
}

/** From 0 to 1 in 8 bits; what is no number is 0. */
std::byte byteOf(float value) {
  const float within = value > 0 ? std::min(value, 1.0F) : 0.0F;
  return static_cast<std::byte>(std::lround(within * 255));
}
float numberOf(std::byte byte) {
  return static_cast<float>(std::to_integer<int>(byte)) / 255;
}

}  // namespace

ExrProcessing::ExrProcessing(ExrValues values)
    : values_(values), codes_(std::size_t{1} << 16U) {
  for (std::size_t bits = 0; bits < codes_.size(); ++bits) {
    const float value = valueOf(static_cast<ExrTex::Half>(bits));
    codes_[bits] =
        byteOf(values_ == ExrValues::kLight ? fromLight(value) : value);
  }
}

Pixels ExrProcessing::pixels(const ExrTex& texture) const {
  if (texture.size().empty()) return {};
  Pixels made = Pixels::make(texture.size());
  const auto width = static_cast<std::size_t>(made.size.width);
  for (int y = 0; y < made.size.height; ++y) {
    std::byte* to = made.row(y);
    for (const ExrTex::Texel& texel :
         texture.texels().subspan(static_cast<std::size_t>(y) * width, width)) {
      const float alpha = valueOf(texel[3]);
      for (std::size_t c = 0; c < 3; ++c) {
        // Light is multiplied by the alpha on both sides, but not in the
        // same curve: it is taken out and put back.
        to[c] = alpha >= 1 || values_ == ExrValues::kNumbers || !(alpha > 0)
                    ? codes_[texel[c]]
                    : byteOf(fromLight(valueOf(texel[c]) / alpha) * alpha);
      }
      to[3] = byteOf(alpha);
      to += 4;
    }
  }
  return made;
}

ExrTex ExrProcessing::texture(const Pixels& pixels) const {
  if (pixels.empty()) return ExrTex({});
  const bool light = values_ == ExrValues::kLight;
  std::array<ExrTex::Half, 256> halves{};
  for (std::size_t code = 0; code < halves.size(); ++code) {
    const float value = numberOf(static_cast<std::byte>(code));
    halves[code] = halfOf(light ? toLight(value) : value);
  }
  ExrTex made(pixels.size);
  auto to = made.texels().begin();
  for (int y = 0; y < pixels.size.height; ++y) {
    const std::byte* from = pixels.row(y);
    for (int x = 0; x < pixels.size.width; ++x, ++to, from += 4) {
      const float alpha = numberOf(from[3]);
      for (std::size_t c = 0; c < 3; ++c) {
        (*to)[c] =
            !light || from[3] == std::byte{255} || from[3] == std::byte{0}
                ? halves[std::to_integer<std::size_t>(from[c])]
                : halfOf(std::min(toLight(numberOf(from[c]) / alpha), 1.0F) *
                         alpha);
      }
      (*to)[3] = halfOf(alpha);
    }
  }
  return made;
}

ExrTex ExrProcessing::halved(const ExrTex& texture) {
  const Size from = texture.size();
  if (from.empty()) return ExrTex({});
  const Size size{std::max(from.width / 2, 1), std::max(from.height / 2, 1)};
  // From the first to the last a place of the smaller side covers: 2, or 3
  // where the side is odd, or the one there is.
  const auto covered = [](int at, int side, int of) {
    return std::pair{at * of / side, (((at + 1) * of) + side - 1) / side};
  };
  ExrTex made(size);
  const auto texels = texture.texels();
  auto to = made.texels().begin();
  for (int y = 0; y < size.height; ++y) {
    const auto [top, bottom] = covered(y, size.height, from.height);
    for (int x = 0; x < size.width; ++x, ++to) {
      const auto [left, right] = covered(x, size.width, from.width);
      std::array<float, 4> sum{};
      for (int row = top; row < bottom; ++row) {
        for (const ExrTex::Texel& texel :
             texels.subspan((static_cast<std::size_t>(row) *
                             static_cast<std::size_t>(from.width)) +
                                static_cast<std::size_t>(left),
                            static_cast<std::size_t>(right - left))) {
          for (std::size_t c = 0; c < 4; ++c) sum[c] += valueOf(texel[c]);
        }
      }
      const auto count = static_cast<float>((bottom - top) * (right - left));
      for (std::size_t c = 0; c < 4; ++c) (*to)[c] = halfOf(sum[c] / count);
    }
  }
  return made;
}

}  // namespace owl::image

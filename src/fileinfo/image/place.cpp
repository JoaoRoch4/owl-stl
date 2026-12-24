// SPDX-License-Identifier: BSD-3-Clause

#include <charconv>
#include <optional>
#include <string_view>

#include "owl/fileinfo/image/imageinfo.h"

namespace owl::fileinfo::image {

namespace {

/** The signed number text starts with, taken off it; none without a sign. */
std::optional<double> takeSigned(std::string_view& text) {
  if (text.empty() || (text.front() != '+' && text.front() != '-')) {
    return std::nullopt;
  }
  const bool below = text.front() == '-';
  text.remove_prefix(1);
  double value = 0;
  const auto [end, error] = std::from_chars(
      text.data(), text.data() + text.size(), value, std::chars_format::fixed);
  if (error != std::errc{}) return std::nullopt;
  text.remove_prefix(static_cast<std::size_t>(end - text.data()));
  return below ? -value : value;
}

}  // namespace

std::optional<Place> placeOf(std::string_view iso6709,
                             std::optional<double>* altitude) {
  const auto latitude = takeSigned(iso6709);
  if (!latitude) return std::nullopt;
  const auto longitude = takeSigned(iso6709);
  if (!longitude) return std::nullopt;
  // Degrees, as phones write them: degrees and minutes run together
  // (+3746.5) go past what a degree can be.
  if (*latitude < -90 || *latitude > 90 || *longitude < -180 ||
      *longitude > 180 || (*latitude == 0 && *longitude == 0)) {
    return std::nullopt;
  }
  if (altitude != nullptr) {
    if (const auto height = takeSigned(iso6709)) *altitude = height;
  }
  return Place{.latitude = *latitude, .longitude = *longitude};
}

}  // namespace owl::fileinfo::image

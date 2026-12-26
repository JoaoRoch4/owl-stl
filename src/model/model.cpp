// SPDX-License-Identifier: BSD-3-Clause

#include "owl/model/model.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <iterator>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

#include "owl/math/vec.h"
#include "owl/model/solid.h"

namespace owl::model {

namespace {

static_assert(std::endian::native == std::endian::little,
              "the file's numbers are the machine's own");

/** The file: this, the vertices, the indices, the distances, each of these
 * 32767ths of reach, and the pictures. */
struct Header {
  std::array<char, 4> magic;
  std::uint32_t version;
  std::uint32_t vertices;
  std::uint32_t indices;
  std::uint32_t opaque;
  arr3<std::uint32_t> points; /**< Of the distances' grid. */
  vec3 first;
  float cell;
  float reach;
  arr3<std::uint32_t> pictures; /**< Their bytes. */
};
static_assert(sizeof(Header) == 64 && std::is_trivially_copyable_v<Header>);

constexpr std::array<char, 4> kMagic{'O', 'W', 'L', '3'};
constexpr std::uint32_t kVersion = 1;
constexpr float kWhole = 32767;
/** Far over any model an app carries: a broken header asks for no memory. */
constexpr std::uint32_t kMost = 1U << 24U;

/** The next count of T in file, which then starts after them. */
template <typename T>
std::optional<std::vector<T>> take(std::span<const std::byte>& file,
                                   std::size_t count) {
  static_assert(std::is_trivially_copyable_v<T>);
  if (file.size() / sizeof(T) < count) return std::nullopt;
  std::vector<T> values(count);
  std::ranges::copy(file.first(count * sizeof(T)),
                    std::as_writable_bytes(std::span(values)).begin());
  file = file.subspan(count * sizeof(T));
  return values;
}

template <typename T>
void put(Bytes& file, std::span<const T> values) {
  std::ranges::copy(std::as_bytes(values), std::back_inserter(file));
}

bool sound(const Header& header) {
  const auto some = [](std::uint32_t count) {
    return count > 0 && count < kMost;
  };
  return header.magic == kMagic && header.version == kVersion &&
         some(header.vertices) && some(header.indices) &&
         header.indices % 3 == 0 && header.opaque % 3 == 0 &&
         header.opaque <= header.indices &&
         std::ranges::all_of(
             header.points,
             [](std::uint32_t side) { return side >= 2 && side <= 1024; }) &&
         header.cell > 0 && header.reach > 0;
}

std::unexpected<Error> refused(const char* why) {
  return std::unexpected(Error{.message = std::string("OWL3: ") + why});
}

}  // namespace

bool Model::looksLike(std::span<const std::byte> file) {
  const auto magic = std::as_bytes(std::span(kMagic));
  return file.size() >= magic.size() &&
         std::ranges::equal(file.first(magic.size()), magic);
}

ModelResult Model::read(std::span<const std::byte> file) {
  if (!looksLike(file)) return refused("not such a file");
  const auto headers = take<Header>(file, 1);
  if (!headers || !sound(headers->front())) {
    return refused("a broken header, or of another version");
  }
  const Header& header = headers->front();
  auto vertices = take<Vertex>(file, header.vertices);
  auto indices = take<std::uint32_t>(file, header.indices);
  const auto distances =
      take<std::int16_t>(file, std::size_t{header.points[0]} *
                                   header.points[1] * header.points[2]);
  auto color = take<std::byte>(file, header.pictures[0]);
  auto normal = take<std::byte>(file, header.pictures[1]);
  auto arm = take<std::byte>(file, header.pictures[2]);
  if (!vertices || !indices || !distances || !color || !normal || !arm ||
      !file.empty()) {
    return refused("cut short, or with more than it says");
  }
  if (std::ranges::max(*indices) >= header.vertices) {
    return refused("a triangle on a vertex it doesn't have");
  }
  Solid::Grid grid{.size = header.points,
                   .first = header.first,
                   .cell = header.cell,
                   .away = {}};
  grid.away.reserve(distances->size());
  std::ranges::transform(
      *distances, std::back_inserter(grid.away), [&](std::int16_t code) {
        return static_cast<float>(code) / kWhole * header.reach;
      });
  return Model{.vertices = std::move(*vertices),
               .indices = std::move(*indices),
               .opaque = header.opaque,
               .reach = header.reach,
               .skin = Solid(std::move(grid)),
               .pictures = {.color = std::move(*color),
                            .normal = std::move(*normal),
                            .arm = std::move(*arm)}};
}

Bytes Model::bytes() const {
  const Solid::Grid& grid = skin.grid();
  const Header header{
      .magic = kMagic,
      .version = kVersion,
      .vertices = static_cast<std::uint32_t>(vertices.size()),
      .indices = static_cast<std::uint32_t>(indices.size()),
      .opaque = opaque,
      .points = grid.size,
      .first = grid.first,
      .cell = grid.cell,
      .reach = reach,
      .pictures = {static_cast<std::uint32_t>(pictures.color.size()),
                   static_cast<std::uint32_t>(pictures.normal.size()),
                   static_cast<std::uint32_t>(pictures.arm.size())}};
  std::vector<std::int16_t> distances;
  distances.reserve(grid.away.size());
  std::ranges::transform(
      grid.away, std::back_inserter(distances), [this](float away) {
        return static_cast<std::int16_t>(
            std::lround(std::clamp(away / reach, -1.0F, 1.0F) * kWhole));
      });
  Bytes file;
  put(file, std::span(&header, 1));
  put(file, std::span(vertices));
  put(file, std::span(indices));
  put(file, std::span(std::as_const(distances)));
  put(file, std::span(pictures.color));
  put(file, std::span(pictures.normal));
  put(file, std::span(pictures.arm));
  return file;
}

}  // namespace owl::model

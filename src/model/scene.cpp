// SPDX-License-Identifier: BSD-3-Clause

#include "owl/model/scene.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "owl/math/affine.h"
#include "owl/math/vec.h"
#include "owl/model/model.h"
#include "owl/model/solid.h"
#include "owl/model/tree.h"

namespace owl::model {

namespace {

// The file: "OWL3", 2, and then each of the scene's lists: how many there are,
// and one after another, field by field. A number is its bytes, a text and a
// list their count and them, and an optional its place, or the last number for
// none. Writer and Reader go over the same fields (each()), so they can't
// disagree.
constexpr std::array<char, 4> kMagic{'O', 'W', 'L', '3'};
constexpr std::uint32_t kVersion = 2;
constexpr std::uint32_t kNone = std::numeric_limits<std::uint32_t>::max();
constexpr float kWhole = 32767;

template <typename T>
concept Plain =
    std::is_trivially_copyable_v<T> &&
    (std::is_arithmetic_v<T> || std::same_as<T, vec2> ||
     std::same_as<T, vec3> || std::same_as<T, affine> ||
     std::same_as<T, Vertex> || std::same_as<T, arr3<std::uint32_t>> ||
     std::same_as<T, std::byte>);

template <typename Visit>
void each(Visit& visit, auto& texture)
  requires std::same_as<std::remove_cvref_t<decltype(texture)>, Texture>
{
  visit(texture.bytes, texture.width, texture.height);
}
template <typename Visit>
void each(Visit& visit, auto& skin)
  requires std::same_as<std::remove_cvref_t<decltype(skin)>, Skin>
{
  visit(skin.name, skin.tint, skin.opaque, skin.rough, skin.metal, skin.glow,
        skin.bumps, skin.clear, skin.see_through, skin.color, skin.normal,
        skin.arm);
}
template <typename Visit>
void each(Visit& visit, auto& part)
  requires std::same_as<std::remove_cvref_t<decltype(part)>, Part>
{
  visit(part.first, part.count, part.slot, part.scale, part.move);
}
template <typename Visit>
void each(Visit& visit, auto& shape)
  requires std::same_as<std::remove_cvref_t<decltype(shape)>, Shape>
{
  visit(shape.name, shape.vertices, shape.indices, shape.reach, shape.parts);
}
template <typename Visit>
void each(Visit& visit, auto& thing)
  requires std::same_as<std::remove_cvref_t<decltype(thing)>, Thing>
{
  visit(thing.name, thing.shape, thing.place, thing.wears);
}
template <typename Visit>
void each(Visit& visit, auto& eye)
  requires std::same_as<std::remove_cvref_t<decltype(eye)>, Eye>
{
  visit(eye.name, eye.place, eye.across, eye.near, eye.far);
}
template <typename Visit>
void each(Visit& visit, auto& sun)
  requires std::same_as<std::remove_cvref_t<decltype(sun)>, Sun>
{
  visit(sun.place, sun.color, sun.power);
}
template <typename Visit>
void each(Visit& visit, auto& scene)
  requires std::same_as<std::remove_cvref_t<decltype(scene)>, Scene>
{
  visit(scene.shapes, scene.textures, scene.skins, scene.things, scene.eyes,
        scene.suns, scene.solid);
}

class Writer {
 public:
  explicit Writer(Bytes& file) : file_(file) {}
  template <typename... T>
  void operator()(const T&... values) {
    (one(values), ...);
  }

 private:
  void one(const Plain auto& value) {
    const auto bytes = std::as_bytes(std::span(&value, 1));
    file_.insert(file_.end(), bytes.begin(), bytes.end());
  }
  void one(const std::string& text) { all(std::span(text)); }
  void one(const std::optional<std::uint32_t>& which) {
    one(which.value_or(kNone));
  }
  void one(const std::optional<Solid::Grid>& grid) {
    one(grid.has_value());
    if (!grid) return;
    // 16 bits each, as a Model's, in 32767ths of the furthest.
    float furthest = 0;
    for (const float away : grid->away) {
      furthest = std::max(furthest, std::abs(away));
    }
    std::vector<std::int16_t> codes;
    codes.reserve(grid->away.size());
    for (const float away : grid->away) {
      codes.push_back(static_cast<std::int16_t>(
          furthest > 0 ? std::lround(away / furthest * kWhole) : 0));
    }
    (*this)(grid->size, grid->first, grid->cell, furthest, codes);
  }
  template <typename T>
  void one(const std::vector<T>& list) {
    if constexpr (Plain<T>) {
      all(std::span(list));
    } else {
      one(static_cast<std::uint32_t>(list.size()));
      for (const T& item : list) one(item);
    }
  }
  template <typename T>
    requires(!Plain<T>)
  void one(const T& fields) {
    each(*this, fields);
  }
  template <typename T>
  void all(std::span<const T> values) {
    one(static_cast<std::uint32_t>(values.size()));
    const auto bytes = std::as_bytes(values);
    file_.insert(file_.end(), bytes.begin(), bytes.end());
  }

  Bytes& file_;
};

class Reader {
 public:
  explicit Reader(std::span<const std::byte> file) : left_(file) {}
  /** Whether all that was asked for was there. */
  [[nodiscard]] bool ok() const { return ok_; }
  [[nodiscard]] bool done() const { return ok_ && left_.empty(); }
  template <typename... T>
  void operator()(T&... values) {
    (one(values), ...);
  }

 private:
  void one(Plain auto& value) { copy(std::span(&value, 1)); }
  // Any other byte than 0 or 1 is no bool.
  void one(bool& value) {
    std::uint8_t byte = 0;
    one(byte);
    ok_ = ok_ && byte <= 1;
    value = byte == 1;
  }
  void one(std::string& text) { all(text); }
  void one(std::optional<std::uint32_t>& which) {
    std::uint32_t number = kNone;
    one(number);
    which = number == kNone ? std::nullopt : std::optional(number);
  }
  void one(std::optional<Solid::Grid>& grid) {
    bool there = false;
    one(there);
    if (!ok_ || !there) return;
    Solid::Grid& made = grid.emplace();
    float furthest = 0;
    std::vector<std::int16_t> codes;
    (*this)(made.size, made.first, made.cell, furthest, codes);
    made.away.reserve(codes.size());
    for (const std::int16_t code : codes) {
      made.away.push_back(static_cast<float>(code) / kWhole * furthest);
    }
  }
  template <typename T>
  void one(std::vector<T>& list) {
    if constexpr (Plain<T>) {
      all(list);
    } else {
      std::uint32_t count = 0;
      one(count);
      // Each takes a byte at least: a broken count asks for no memory.
      ok_ = ok_ && count <= left_.size();
      if (!ok_) return;
      for (std::uint32_t i = 0; i < count && ok_; ++i) {
        one(list.emplace_back());
      }
    }
  }
  template <typename T>
    requires(!Plain<T>)
  void one(T& fields) {
    each(*this, fields);
  }
  void all(auto& list) {
    std::uint32_t count = 0;
    one(count);
    ok_ = ok_ && count <= left_.size() / sizeof(list[0]);
    if (!ok_) return;
    list.resize(count);
    copy(std::span(list));
  }
  template <typename T>
  void copy(std::span<T> to) {
    ok_ = ok_ && to.size_bytes() <= left_.size();
    if (!ok_ || to.empty()) return;
    std::memcpy(to.data(), left_.data(), to.size_bytes());
    left_ = left_.subspan(to.size_bytes());
  }

  std::span<const std::byte> left_;
  bool ok_ = true;
};

std::unexpected<Error> refused(const char* why) {
  return std::unexpected(Error{.message = std::string("OWL3: ") + why});
}

bool within(std::optional<std::uint32_t> which, std::size_t count) {
  return !which || *which < count;
}

/** Whether what each thing of it names is there. */
bool sound(const Scene& scene) {
  const auto shape = [](const Shape& one) {
    return one.reach > 0 && one.indices.size() < kNone &&
           std::ranges::all_of(
               one.indices,
               [&](std::uint32_t vertex) {
                 return vertex < one.vertices.size();
               }) &&
           std::ranges::all_of(
               one.parts,
               [&](const Part& part) {
                 return part.count % 3 == 0 &&
                        part.first <= one.indices.size() &&
                        part.count <= one.indices.size() - part.first;
               });
  };
  const auto skin = [&](const Skin& one) {
    const std::size_t count = scene.textures.size();
    return within(one.color, count) && within(one.normal, count) &&
           within(one.arm, count);
  };
  const auto thing = [&](const Thing& one) {
    return one.shape < scene.shapes.size() &&
           std::ranges::all_of(
               one.wears,
               [&](const auto& which) {
                 return within(which, scene.skins.size());
               });
  };
  const auto texture = [](const Texture& one) {
    return (one.width == 0 && one.height == 0) ||
           one.bytes.size() == std::size_t{one.width} * one.height * 4;
  };
  const auto solid = [](const Solid::Grid& grid) {
    const auto side = [](std::uint32_t points) {
      return points >= 2 && points <= 1024;
    };
    return std::ranges::all_of(grid.size, side) && grid.cell > 0 &&
           grid.away.size() ==
               std::size_t{grid.size[0]} * grid.size[1] * grid.size[2];
  };
  return (!scene.solid || solid(*scene.solid)) &&
         std::ranges::all_of(scene.shapes, shape) &&
         std::ranges::all_of(scene.skins, skin) &&
         std::ranges::all_of(scene.things, thing) &&
         std::ranges::all_of(scene.textures, texture);
}

}  // namespace

std::optional<Scene::Box> Scene::box() const {
  constexpr float kFar = std::numeric_limits<float>::max();
  // Each shape's own box once, however many stand there.
  std::vector<Box> of_shapes;
  for (const Shape& shape : shapes) {
    Box box{.low = {kFar, kFar, kFar}, .high = {-kFar, -kFar, -kFar}};
    for (const Vertex& vertex : shape.vertices) {
      for (std::size_t axis = 0; axis < 3; ++axis) {
        const float at =
            static_cast<float>(vertex.at.at(axis)) / kWhole * shape.reach;
        box.low[axis] = std::min(box.low[axis], at);
        box.high[axis] = std::max(box.high[axis], at);
      }
    }
    of_shapes.push_back(box);
  }
  std::optional<Box> made;
  for (const Thing& thing : things) {
    const Box& box = of_shapes[thing.shape];
    if (box.low.x > box.high.x) continue;
    for (int corner = 0; corner < 8; ++corner) {
      const vec3 at =
          thing.place.point({(corner & 1) != 0 ? box.high.x : box.low.x,
                             (corner & 2) != 0 ? box.high.y : box.low.y,
                             (corner & 4) != 0 ? box.high.z : box.low.z});
      if (!made) made = Box{.low = at, .high = at};
      for (std::size_t axis = 0; axis < 3; ++axis) {
        made->low[axis] = std::min(made->low[axis], at[axis]);
        made->high[axis] = std::max(made->high[axis], at[axis]);
      }
    }
  }
  return made;
}

std::size_t Scene::triangles() const {
  std::size_t made = 0;
  for (const Thing& thing : things) {
    made += shapes[thing.shape].indices.size() / 3;
  }
  return made;
}

std::optional<Solid::Grid> solidOf(const Scene& scene, SolidDetail detail) {
  const auto box = scene.box();
  if (!box || detail.cells <= 0) return std::nullopt;
  const vec3 middle = box->middle();
  std::vector<Triangle> triangles;
  for (const Thing& thing : scene.things) {
    const Shape& shape = scene.shapes[thing.shape];
    const auto corner = [&](std::uint32_t index) {
      const auto& at = shape.vertices[shape.indices[index]].at;
      const auto along = [&](std::size_t axis) {
        return static_cast<float>(at.at(axis)) / kWhole * shape.reach;
      };
      return thing.place.point({along(0), along(1), along(2)}) - middle;
    };
    for (const Part& part : shape.parts) {
      const auto skin = part.slot < thing.wears.size() ? thing.wears[part.slot]
                                                       : std::nullopt;
      if (skin && scene.skins[*skin].see_through) continue;
      for (std::uint32_t i = 0; i < part.count; i += 3) {
        const std::uint32_t at = part.first + i;
        triangles.push_back({corner(at), corner(at + 1), corner(at + 2)});
      }
    }
  }
  if (triangles.empty()) return std::nullopt;
  const vec3 half = box->half();
  const float longest = 2 * std::max({half.x, half.y, half.z});
  if (!(longest > 0)) return std::nullopt;
  auto grid = distancesOf(Tree(std::move(triangles)), half,
                          {.cell = longest / static_cast<float>(detail.cells),
                           .margin = longest / 16,
                           .furthest = longest / 8,
                           .ways = detail.ways});
  grid.first = grid.first + middle;
  return grid;
}

bool Scene::looksLike(std::span<const std::byte> file) {
  std::array<char, 4> magic{};
  std::uint32_t version = 0;
  Reader reader(file);
  for (char& letter : magic) reader(letter);
  reader(version);
  return reader.ok() && magic == kMagic && version == kVersion;
}

SceneResult Scene::read(std::span<const std::byte> file) {
  if (!looksLike(file)) return refused("no scene, or of another version");
  Scene made;
  Reader reader(file.subspan(sizeof(kMagic) + sizeof(kVersion)));
  reader(made);
  if (!reader.done()) return refused("cut short, or with more than it says");
  if (!sound(made)) return refused("it names something it doesn't have");
  return made;
}

Bytes Scene::bytes() const {
  Bytes file;
  Writer writer(file);
  for (const char letter : kMagic) writer(letter);
  writer(kVersion, *this);
  return file;
}

}  // namespace owl::model

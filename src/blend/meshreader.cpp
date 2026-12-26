// SPDX-License-Identifier: BSD-3-Clause

#include "meshreader.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <numeric>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "cornernormals.h"
#include "owl/blend/blendfile.h"
#include "owl/blend/blendscene.h"
#include "owl/math/vec.h"

namespace owl::blend::detail {

namespace {

/** What a mesh keeps a number for each of. */
enum class Domain : std::uint8_t { kPoint, kEdge, kFace, kCorner };
/** Until 5.0, each has a list of its own. */
constexpr std::array<std::string_view, 4> kLists{"vdata", "edata", "pdata",
                                                 "ldata"};

/** What one of those numbers is. */
enum class Kind : std::uint8_t {
  kOther,
  kBool,
  kInt,
  kInt2,
  kShort2,
  kFloat2,
  kFloat3,
};
struct KindCode {
  int code;
  Kind kind;
};
/** By the number a list has for it (eCustomDataType)... */
constexpr auto kListKinds = std::to_array<KindCode>({
    {.code = 11, .kind = Kind::kInt},
    {.code = 41, .kind = Kind::kShort2},
    {.code = 46, .kind = Kind::kInt2},
    {.code = 48, .kind = Kind::kFloat3},
    {.code = 49, .kind = Kind::kFloat2},
    {.code = 50, .kind = Kind::kBool},
});
/** ...and by the one 5.0's single list has (AttrType). */
constexpr auto kStorageKinds = std::to_array<KindCode>({
    {.code = 0, .kind = Kind::kBool},
    {.code = 2, .kind = Kind::kShort2},
    {.code = 3, .kind = Kind::kInt},
    {.code = 4, .kind = Kind::kInt2},
    {.code = 6, .kind = Kind::kFloat2},
    {.code = 7, .kind = Kind::kFloat3},
});
/** The list's, of normals that aren't the faces' own; it had no name then. */
constexpr int kNormalsCode = 41;
/** Of 3.4's uvs, and before: two floats and a flag. */
constexpr int kOldUvsCode = 16;

Kind kindOf(std::span<const KindCode> known, int code) {
  const auto found = std::ranges::find(known, code, &KindCode::code);
  return found == known.end() ? Kind::kOther : found->kind;
}

/** One attribute: a number, or a few, for each point, edge, face or corner. */
struct Column {
  std::string name;
  Domain domain = Domain::kPoint;
  Kind kind = Kind::kOther;
  std::span<const std::byte> bytes;
  bool single = false; /**< One for them all. */
  bool in_use = false; /**< Of several uvs, the ones that are drawn. */
};

/** An attribute's numbers, as many as asked for: none if it has fewer. */
template <typename T>
  requires std::is_trivially_copyable_v<T>
std::vector<T> read(const Column* column, std::size_t count) {
  if (column == nullptr) return {};
  std::vector<T> made(count);
  if (column->single) {
    if (column->bytes.size() < sizeof(T)) return {};
    T one{};
    std::memcpy(&one, column->bytes.data(), sizeof(T));
    std::ranges::fill(made, one);
    return made;
  }
  if (column->bytes.size() / sizeof(T) < count) return {};
  if (count > 0) {
    std::memcpy(made.data(), column->bytes.data(), count * sizeof(T));
  }
  return made;
}

std::vector<Column> storageOf(const BlendStruct& mesh) {
  std::vector<Column> made;
  const auto storage = mesh.to("attribute_storage");
  const auto count = storage.value<std::size_t>("dna_attributes_num");
  const std::string uvs = mesh.text("default_uv_map_attribute");
  for (const auto& one :
       storage.array("dna_attributes") | std::views::take(count)) {
    const auto domain = one.value<int>("domain");
    if (domain < 0 || std::cmp_greater_equal(domain, kLists.size())) continue;
    constexpr int kSingle = 1;
    Column column{.name = one.text("name"),
                  .domain = static_cast<Domain>(domain),
                  .kind = kindOf(kStorageKinds, one.value<int>("data_type")),
                  .bytes = one.to("data").bytes("data"),
                  .single = one.value<int>("storage_type") == kSingle};
    column.in_use = !column.name.empty() && column.name == uvs;
    made.push_back(std::move(column));
  }
  return made;
}

/** 3.4's uvs without their flags. */
std::vector<vec2> oldUvs(const BlendStruct& layer) {
  std::vector<vec2> made;
  for (const auto& one : layer.array("data")) {
    made.push_back({one.value<float>("uv", 0), one.value<float>("uv", 1)});
  }
  return made;
}

void listsOf(const BlendStruct& mesh, std::vector<Column>& made,
             std::vector<UvMap>& uvs) {
  // No std::views::enumerate nor zip: the NDK's libc++ has none.
  for (std::size_t index = 0; index < kLists.size(); ++index) {
    const auto list = mesh.to(kLists[index]);
    std::map<int, int> met;
    for (const auto& layer :
         list.array("layers") |
             std::views::take(list.value<std::size_t>("totlayer"))) {
      const int code = layer.value<int>("type");
      const bool in_use = met[code]++ == layer.value<int>("active_rnd");
      if (code == kOldUvsCode) {
        uvs.insert(in_use ? uvs.begin() : uvs.end(),
                   {.name = layer.text("name"), .at = oldUvs(layer)});
        continue;
      }
      made.push_back(
          {.name = code == kNormalsCode ? "custom_normal" : layer.text("name"),
           .domain = static_cast<Domain>(index),
           .kind = kindOf(kListKinds, code),
           .bytes = layer.bytes("data"),
           .in_use = in_use});
    }
  }
}

/** The attributes of a mesh, whichever way its Blender kept them. */
class Columns {
 public:
  explicit Columns(const BlendStruct& mesh) : columns_(storageOf(mesh)) {
    listsOf(mesh, columns_, old_uvs_);
  }

  [[nodiscard]] const Column* find(std::string_view name, Domain domain,
                                   Kind kind) const {
    const auto found = std::ranges::find_if(columns_, [&](const Column& one) {
      return one.name == name && one.domain == domain && one.kind == kind;
    });
    return found == columns_.end() ? nullptr : &*found;
  }

  /** The uvs of each corner, the ones in use first. */
  [[nodiscard]] std::vector<UvMap> uvs(std::size_t corners) const {
    std::vector<UvMap> made = old_uvs_;
    for (const auto& one : columns_) {
      // A dot ahead: Blender's own, as what is selected.
      if (one.domain != Domain::kCorner || one.kind != Kind::kFloat2 ||
          one.name.starts_with('.')) {
        continue;
      }
      made.insert(one.in_use ? made.begin() : made.end(),
                  {.name = one.name, .at = read<vec2>(&one, corners)});
    }
    std::erase_if(made,
                  [&](const UvMap& map) { return map.at.size() != corners; });
    return made;
  }

 private:
  std::vector<Column> columns_;
  std::vector<UvMap> old_uvs_;
};

/** A field of each item of an array, as Blender kept a mesh until 3.4. */
template <typename T>
std::vector<T> each(const std::vector<BlendStruct>& items,
                    std::string_view field, std::size_t count) {
  std::vector<T> made;
  if (items.size() < count) return made;
  made.reserve(count);
  for (const auto& item : items | std::views::take(count)) {
    made.push_back(item.value<T>(field));
  }
  return made;
}

/** Which bit of each says so. */
std::vector<bool> bits(const std::vector<int>& flags, int bit, bool set) {
  std::vector<bool> made;
  made.reserve(flags.size());
  for (const int flag : flags) made.push_back(((flag & bit) != 0) == set);
  return made;
}

std::vector<bool> bools(const Column* column, std::size_t count) {
  std::vector<bool> made;
  for (const auto one : read<std::uint8_t>(column, count)) {
    made.push_back(one != 0);
  }
  return made;
}

/** A mesh as Blender has it, before anything is worked out; z up. */
struct Raw {
  std::vector<vec3> points;
  std::vector<int> corners; /**< Each one's point. */
  std::vector<int> starts;  /**< Each face's first corner, and the end. */
  std::vector<int> slots;   /**< Each face's material. */
  std::vector<bool> flat;   /**< Each face; empty: none. */
  std::vector<std::array<int, 2>> edges;
  std::vector<bool> sharp; /**< Each edge; empty: none. */
};

Raw rawOf(const BlendStruct& mesh, const Columns& columns) {
  const auto count = [&](std::string_view field) {
    return static_cast<std::size_t>(std::max(0, mesh.value<int>(field)));
  };
  const std::size_t points = count("totvert");
  const std::size_t edges = count("totedge");
  const std::size_t faces = count("totpoly");
  const std::size_t corners = count("totloop");
  Raw raw{
      .points = read<vec3>(
          columns.find("position", Domain::kPoint, Kind::kFloat3), points),
      .corners = read<int>(
          columns.find(".corner_vert", Domain::kCorner, Kind::kInt), corners),
      .starts = mesh.numbers<int>("poly_offset_indices", faces + 1),
      .slots = read<int>(
          columns.find("material_index", Domain::kFace, Kind::kInt), faces),
      .flat =
          bools(columns.find("sharp_face", Domain::kFace, Kind::kBool), faces),
      .edges = read<std::array<int, 2>>(
          columns.find(".edge_verts", Domain::kEdge, Kind::kInt2), edges),
      .sharp =
          bools(columns.find("sharp_edge", Domain::kEdge, Kind::kBool), edges)};

  if (raw.points.empty()) {
    for (const auto& point : mesh.array("mvert") | std::views::take(points)) {
      raw.points.push_back({point.value<float>("co", 0),
                            point.value<float>("co", 1),
                            point.value<float>("co", 2)});
    }
  }
  if (raw.corners.empty()) {
    raw.corners = each<int>(mesh.array("mloop"), "v", corners);
  }
  if (raw.starts.size() != faces + 1) {
    const auto old = mesh.array("mpoly");
    raw.starts = each<int>(old, "loopstart", faces);
    raw.starts.push_back(static_cast<int>(corners));
    raw.slots = each<int>(old, "mat_nr", faces);
    constexpr int kSmooth = 1;
    raw.flat = bits(each<int>(old, "flag", faces), kSmooth, false);
  }
  if (raw.edges.empty()) {
    const auto old = mesh.array("medge");
    const auto one = each<int>(old, "v1", edges);
    const auto other = each<int>(old, "v2", edges);
    for (std::size_t i = 0; i < std::min(one.size(), other.size()); ++i) {
      raw.edges.push_back({one[i], other[i]});
    }
    constexpr int kSharp = 1 << 9;
    raw.sharp = bits(each<int>(old, "flag", edges), kSharp, true);
  }
  return raw;
}

/** Whether every number of raw is of something it has. */
bool sound(const Raw& raw, std::size_t faces) {
  const auto points = static_cast<int>(raw.points.size());
  return raw.starts.size() == faces + 1 && faces > 0 &&
         raw.starts.front() == 0 &&
         raw.starts.back() == static_cast<int>(raw.corners.size()) &&
         std::ranges::is_sorted(raw.starts) &&
         std::ranges::all_of(raw.corners, [&](int point) {
           return point >= 0 && point < points;
         });
}

/** Blender's z up made y up. */
vec3 upright(vec3 v) { return {v.x, v.z, -v.y}; }

/** The corners of a face, three a triangle, by their place in it. */
class Cutter {
 public:
  /** face: its corners' points, around normal. */
  template <typename Add>
  void cut(std::span<const vec3> face, vec3 normal, const Add& add) {
    flatten(face, normal);
    left_.resize(face.size());
    std::iota(left_.begin(), left_.end(), std::size_t{0});
    // Ear by ear: a corner that sticks out, with no other in its triangle. Of a
    // face that is folded, or crosses itself, there may be none: any will do.
    std::size_t tried = 0;
    std::size_t at = 0;
    while (left_.size() > 3) {
      const std::size_t count = left_.size();
      at %= count;
      const std::size_t before = left_[(at + count - 1) % count];
      const std::size_t after = left_[(at + 1) % count];
      if (tried < count && !ear(before, left_[at], after)) {
        ++at;
        ++tried;
        continue;
      }
      add(before, left_[at], after);
      left_.erase(left_.begin() + static_cast<std::ptrdiff_t>(at));
      tried = 0;
      // Not the next one: a fan of slivers.
      ++at;
    }
    if (left_.size() == 3) add(left_[0], left_[1], left_[2]);
  }

 private:
  /** The points on the plane they are nearly on. */
  void flatten(std::span<const vec3> face, vec3 normal) {
    const vec3 far{std::abs(normal.x), std::abs(normal.y), std::abs(normal.z)};
    const vec3 along = far.x <= far.y && far.x <= far.z ? vec3{1, 0, 0}
                       : far.y <= far.z                 ? vec3{0, 1, 0}
                                                        : vec3{0, 0, 1};
    const vec3 right = normalized(cross(along, normal));
    const vec3 up = cross(normal, right);
    flat_.clear();
    for (const vec3 point : face) {
      flat_.push_back({dot(point - face[0], right), dot(point - face[0], up)});
    }
  }
  [[nodiscard]] bool ear(std::size_t a, std::size_t b, std::size_t c) const {
    const vec2 at = flat_[a];
    const vec2 to = flat_[b];
    const vec2 end = flat_[c];
    if (cross(to - at, end - at) <= 0) return false;
    return std::ranges::none_of(left_, [&](std::size_t one) {
      const vec2 p = flat_[one];
      // One at the same place as a corner is a hole's, joined by a cut.
      if (p == at || p == to || p == end) return false;
      return cross(to - at, p - at) >= 0 && cross(end - to, p - to) >= 0 &&
             cross(at - end, p - end) >= 0;
    });
  }

  std::vector<vec2> flat_;
  std::vector<std::size_t> left_;
};

/** Each face in triangles, together with the others of its material. */
std::vector<Mesh::Part> partsOf(const Raw& raw,
                                std::span<const vec3> face_normals) {
  std::map<std::size_t, std::vector<std::uint32_t>> slots;
  Cutter cutter;
  std::vector<vec3> face;
  for (std::size_t one = 0; one < face_normals.size(); ++one) {
    const auto first = static_cast<std::uint32_t>(raw.starts[one]);
    const auto end = static_cast<std::uint32_t>(raw.starts[one + 1]);
    if (end - first < 3) continue;
    const int slot = raw.slots.empty() ? 0 : std::max(0, raw.slots[one]);
    auto& into = slots[static_cast<std::size_t>(slot)];
    const auto add = [&](std::size_t a, std::size_t b, std::size_t c) {
      for (const std::size_t corner : {a, b, c}) {
        into.push_back(first + static_cast<std::uint32_t>(corner));
      }
    };
    face.clear();
    for (std::uint32_t corner = first; corner < end; ++corner) {
      face.push_back(raw.points[static_cast<std::size_t>(raw.corners[corner])]);
    }
    cutter.cut(face, face_normals[one], add);
  }
  std::vector<Mesh::Part> made;
  for (auto& [slot, corners] : slots) {
    made.push_back({.slot = slot, .corners = std::move(corners)});
  }
  return made;
}

}  // namespace

Mesh readMesh(const BlendFile& file, const BlendStruct& mesh,
              std::optional<float> sharp) {
  Mesh made{
      .name = mesh.name(), .at = {}, .normals = {}, .uvs = {}, .parts = {}};
  const Columns columns(mesh);
  Raw raw = rawOf(mesh, columns);
  const auto faces =
      static_cast<std::size_t>(std::max(0, mesh.value<int>("totpoly")));
  if (!sound(raw, faces)) return made;

  // Until 4.1 the sharp edges, and the normals of its own, were only for a mesh
  // that asked for them, with an angle.
  constexpr int kOwnNormalsVersion = 401;
  constexpr int kAutoSmooth = 1 << 5;
  if (file.version() < kOwnNormalsVersion) {
    const bool asked = (mesh.value<int>("flag") & kAutoSmooth) != 0;
    sharp =
        asked ? std::optional(mesh.value<float>("smoothresh")) : std::nullopt;
    if (!asked) raw.sharp.clear();
  }
  const bool own = file.version() >= kOwnNormalsVersion || sharp.has_value();
  const std::size_t corners = raw.corners.size();
  const auto named = [&](Kind kind) {
    return own ? columns.find("custom_normal", Domain::kCorner, kind) : nullptr;
  };
  const Shape shape{.points = raw.points,
                    .corners = raw.corners,
                    .starts = raw.starts,
                    .edges = raw.edges,
                    .flat = raw.flat,
                    .sharp = raw.sharp};
  const auto face_normals = faceNormals(shape);
  made.normals = read<vec3>(named(Kind::kFloat3), corners);
  if (made.normals.empty()) {
    const auto turned =
        read<std::array<std::int16_t, 2>>(named(Kind::kShort2), corners);
    made.normals = cornerNormals(shape, face_normals, sharp, turned);
  }
  made.parts = partsOf(raw, face_normals);
  made.uvs = columns.uvs(corners);
  made.at.reserve(corners);
  for (const int point : raw.corners) {
    made.at.push_back(upright(raw.points[static_cast<std::size_t>(point)]));
  }
  std::ranges::transform(made.normals, made.normals.begin(), &upright);
  return made;
}

}  // namespace owl::blend::detail

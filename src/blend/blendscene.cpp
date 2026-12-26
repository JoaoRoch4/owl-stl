// SPDX-License-Identifier: BSD-3-Clause

#include "owl/blend/blendscene.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "meshreader.h"
#include "nodes.h"
#include "owl/blend/blendfile.h"
#include "owl/math/affine.h"
#include "owl/math/vec.h"

namespace owl::blend {

namespace {

/** Parents and collections go round in a broken file. */
constexpr int kDeepest = 64;

/** What an object is (Object's type), of those that draw something here. */
enum class Kind : std::uint8_t { kMesh = 1, kLight = 10, kCamera = 11 };
/** And of those that Blender would draw, and this doesn't. */
struct Other {
  int type;
  std::string_view name;
};
constexpr auto kOthers = std::to_array<Other>({
    {.type = 2, .name = "curve"},
    {.type = 3, .name = "surface"},
    {.type = 4, .name = "text"},
    {.type = 5, .name = "metaball"},
    {.type = 27, .name = "hair curves"},
    {.type = 28, .name = "point cloud"},
    {.type = 29, .name = "volume"},
    {.type = 30, .name = "grease pencil"},
});

/** Around one of the three axes, by the right hand. */
affine turned(std::size_t axis, float radians) {
  const float c = std::cos(radians);
  const float s = std::sin(radians);
  const std::array<affine, 3> all{affine{.y = {0, c, s}, .z = {0, -s, c}},
                                  affine{.x = {c, 0, -s}, .z = {s, 0, c}},
                                  affine{.x = {c, s, 0}, .y = {-s, c, 0}}};
  return all.at(axis);
}

/** By a quaternion: w, x, y and z. */
affine turned(std::array<float, 4> q) {
  float long_ = 0;
  for (const float part : q) long_ += part * part;
  if (long_ == 0) return {};
  for (float& part : q) part /= std::sqrt(long_);
  const auto [w, x, y, z] = q;
  return {.x = {1 - (2 * ((y * y) + (z * z))), 2 * ((x * y) + (w * z)),
                2 * ((x * z) - (w * y))},
          .y = {2 * ((x * y) - (w * z)), 1 - (2 * ((x * x) + (z * z))),
                2 * ((y * z) + (w * x))},
          .z = {2 * ((x * z) + (w * y)), 2 * ((y * z) - (w * x)),
                1 - (2 * ((x * x) + (y * y)))}};
}

vec3 threeOf(const BlendStruct& from, std::string_view field) {
  return {from.value<float>(field, 0), from.value<float>(field, 1),
          from.value<float>(field, 2)};
}

/** Rotated by an object's fields: of its own, or the delta ones, which are the
 * same with a d ahead. */
affine rotated(const BlendStruct& object, bool delta) {
  const auto field = [&](std::string_view name) {
    return (delta ? "d" : "") + std::string(name);
  };
  // Which axis is first, and so on, by rotmode: 1 is XYZ.
  constexpr std::array<std::array<std::size_t, 3>, 6> kOrders{
      {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}}};
  const int mode = object.value<int>("rotmode");
  if (mode >= 1 && std::cmp_less_equal(mode, kOrders.size())) {
    const vec3 angles = threeOf(object, field("rot"));
    affine made;
    for (const std::size_t axis :
         kOrders.at(static_cast<std::size_t>(mode) - 1)) {
      made = turned(axis, angles[axis]) * made;
    }
    return made;
  }
  if (mode == 0) {
    const std::string name = field("quat");
    return turned({object.value<float>(name, 0), object.value<float>(name, 1),
                   object.value<float>(name, 2), object.value<float>(name, 3)});
  }
  const vec3 axis = normalized(threeOf(object, field("rotAxis")));
  const float half = object.value<float>(field("rotAngle")) / 2;
  const vec3 way = axis * std::sin(half);
  return turned({std::cos(half), way.x, way.y, way.z});
}

/** An object's place in its parent, or in the world. */
affine localOf(const BlendStruct& object) {
  const vec3 size = threeOf(object, "size");
  // Until 2.5 the delta one was what is added, not a share.
  const vec3 more =
      object.has("dscale") ? threeOf(object, "dscale") : vec3{1, 1, 1};
  affine made = rotated(object, true) * rotated(object, false);
  made.x = made.x * (size.x * more.x);
  made.y = made.y * (size.y * more.y);
  made.z = made.z * (size.z * more.z);
  made.at = threeOf(object, "loc") + threeOf(object, "dloc");
  return made;
}

affine matrixOf(const BlendStruct& object, std::string_view field) {
  const auto column = [&](std::size_t which) {
    return vec3{object.value<float>(field, which * 4),
                object.value<float>(field, (which * 4) + 1),
                object.value<float>(field, (which * 4) + 2)};
  };
  return {.x = column(0), .y = column(1), .z = column(2), .at = column(3)};
}

affine placeOf(const BlendStruct& object, int depth = 0) {
  const auto parent = object.to("parent");
  const affine local = localOf(object);
  if (!parent || depth > kDeepest) return local;
  return placeOf(parent, depth + 1) * matrixOf(object, "parentinv") * local;
}

/** Blender's world, z up, in ours; and back. */
constexpr affine kUpright{.x = {1, 0, 0}, .y = {0, 0, -1}, .z = {0, 1, 0}};
constexpr affine kLying{.x = {1, 0, 0}, .y = {0, 0, 1}, .z = {0, -1, 0}};
static_assert(kUpright * kLying == affine{});

/** The place in of a thing, or none of it. */
template <typename T>
std::optional<std::size_t> placeIn(const std::vector<T>& all, const T& one) {
  const auto found = std::ranges::find(all, one);
  return found == all.end()
             ? std::nullopt
             : std::optional(static_cast<std::size_t>(found - all.begin()));
}

/** The angle past which an edge is sharp, of a "Smooth by Angle" (since 4.1,
 * a modifier), if that is what modifier is. */
std::optional<float> sharpAngle(const BlendStruct& modifier) {
  const std::string name = modifier.to("node_group").name();
  if (!name.starts_with("Smooth by Angle") &&
      !name.starts_with("Auto Smooth")) {
    return std::nullopt;
  }
  constexpr int kFloat = 2;
  constexpr int kDouble = 8;
  for (const auto& one :
       modifier.to("settings").to("properties").to("data").list("group")) {
    // A float is kept in the bits of an int, and a double in two's.
    const auto data = one.to("data");
    const std::array<std::int32_t, 2> bits{data.value<std::int32_t>("val"),
                                           data.value<std::int32_t>("val2")};
    if (one.value<int>("type") == kFloat) return std::bit_cast<float>(bits[0]);
    if (one.value<int>("type") == kDouble) {
      return static_cast<float>(std::bit_cast<double>(bits));
    }
  }
  return std::numbers::pi_v<float> / 6;
}

}  // namespace

vec2 Painted::of(vec2 uv) const {
  const vec2 scaled{uv.x * scale.x, uv.y * scale.y};
  const float c = std::cos(turn);
  const float s = std::sin(turn);
  return vec2{(scaled.x * c) - (scaled.y * s),
              (scaled.x * s) + (scaled.y * c)} +
         move;
}

/** Fills a BlendScene from its file. */
class SceneReader {
 public:
  explicit SceneReader(BlendScene& scene) : scene_(scene) {}

  void read() {
    const auto& file = scene_.file_;
    auto scene = file.global().to("curscene");
    if (!scene) {
      const auto scenes = file.all("SC");
      if (!scenes.empty()) scene = scenes.front();
    }
    camera_ = scene.to("camera");
    const auto layers = scene.list("view_layers");
    if (!layers.empty()) {
      for (const auto& layer : layers.front().list("layer_collections")) {
        addLayer(layer, 0);
      }
    } else {
      // Older than collections, or a library of parts, with no scene.
      for (const auto& object : file.all("OB")) add(object, {}, {}, 0);
    }
    if (const auto world = scene.to("world")) {
      scene_.world_ = detail::readWorld(world, picture_);
    }
    std::ranges::stable_partition(scene_.cameras_, [&](const Camera& one) {
      return one.name == camera_.name();
    });
  }

 private:
  void addLayer(const BlendStruct& layer, int depth) {
    constexpr int kExcluded = 1 << 4;
    const auto collection = layer.to("collection");
    if ((layer.value<int>("flag") & kExcluded) != 0 || depth > kDeepest ||
        hidden(collection)) {
      return;
    }
    for (const auto& one : collection.list("gobject")) {
      const auto object = one.to("ob");
      // It may be in several.
      if (std::ranges::contains(met_, object)) continue;
      met_.push_back(object);
      add(object, {}, {}, 0);
    }
    for (const auto& child : layer.list("layer_collections")) {
      addLayer(child, depth + 1);
    }
  }

  static bool hidden(const BlendStruct& collection) {
    constexpr int kNotRendered = 1 << 3;
    return (collection.value<int>("flag") & kNotRendered) != 0;
  }

  /** An object, of the collection that stands at around (Blender's space),
   * called of. */
  void add(const BlendStruct& object, const affine& around,
           const std::string& of, int depth) {
    constexpr int kNotRendered = 1 << 2;
    if (!object || depth > kDeepest ||
        (object.value<int>("restrictflag") & kNotRendered) != 0) {
      return;
    }
    const std::string name = of + object.name();
    const affine place = around * placeOf(object);
    const auto data = object.to("data");
    const int type = object.value<int>("type");
    if (type != 0 && data && data.type() == "ID") {
      scene_.missed_.push_back({.name = name, .what = "in another file"});
    } else if (type == static_cast<int>(Kind::kMesh)) {
      addThing(object, data, name, place);
    } else if (type == static_cast<int>(Kind::kCamera)) {
      addCamera(data, name, place);
    } else if (type == static_cast<int>(Kind::kLight)) {
      addLight(data, name, place);
    } else if (const auto other =
                   std::ranges::find(kOthers, type, &Other::type);
               other != kOthers.end()) {
      scene_.missed_.push_back(
          {.name = name, .what = std::string(other->name)});
    }
    constexpr int kInstance = 1 << 8;
    if ((object.value<int>("transflag") & kInstance) != 0) {
      const auto collection = object.to("dup_group");
      const affine from{.at = -threeOf(collection, "dupli_ofs")};
      addInstance(collection, place * from, name + "/", depth + 1);
    }
  }

  void addInstance(const BlendStruct& collection, const affine& around,
                   const std::string& of, int depth) {
    if (depth > kDeepest || hidden(collection)) return;
    for (const auto& one : collection.list("gobject")) {
      add(one.to("ob"), around, of, depth);
    }
    for (const auto& child : collection.list("children")) {
      addInstance(child.to("collection"), around, of, depth + 1);
    }
  }

  void addThing(const BlendStruct& object, const BlendStruct& mesh,
                const std::string& name, const affine& place) {
    std::optional<float> sharp;
    for (const auto& one : object.list("modifiers")) {
      const auto modifier = one.has("modifier") ? one.to("modifier") : one;
      constexpr int kRendered = 1 << 1;
      constexpr int kTriangulate = 43;
      if ((modifier.value<int>("mode") & kRendered) == 0 ||
          modifier.value<int>("type") == kTriangulate) {
        continue;
      }
      if (const auto angle = sharpAngle(one)) {
        sharp = angle;
      } else {
        scene_.missed_.push_back(
            {.name = name, .what = "modifier " + modifier.text("name")});
      }
    }
    for (const auto& one : object.list("constraints")) {
      scene_.missed_.push_back(
          {.name = name, .what = "constraint " + one.text("name")});
    }
    const Key key{.mesh = mesh, .sharp = sharp};
    auto at = placeIn(meshes_, key);
    if (!at) {
      at = meshes_.size();
      meshes_.push_back(key);
      scene_.meshes_.push_back(detail::readMesh(scene_.file_, mesh, sharp));
    }
    if (scene_.meshes_[*at].parts.empty()) return;  // Only points, or edges.
    scene_.things_.push_back({.name = name,
                              .mesh = *at,
                              .place = kUpright * place * kLying,
                              .wears = wearsOf(object, mesh)});
  }

  std::vector<std::optional<std::size_t>> wearsOf(const BlendStruct& object,
                                                  const BlendStruct& mesh) {
    // Each slot's is the mesh's, or this object's own.
    const auto shared = mesh.pointers("mat");
    const auto own = object.pointers("mat");
    const auto its_own = object.bytes("matbits");
    std::vector<std::optional<std::size_t>> made;
    for (std::size_t slot = 0; slot < std::max(shared.size(), own.size());
         ++slot) {
      const bool mine = slot < its_own.size() && its_own[slot] != std::byte{0};
      const auto& from = mine ? own : shared;
      made.push_back(slot < from.size() ? material(from[slot]) : std::nullopt);
    }
    // The block may be longer than there are slots.
    const auto slots = object.value<int>("totcol");
    if (slots >= 0 && std::cmp_less(slots, made.size())) {
      made.resize(static_cast<std::size_t>(slots));
    }
    return made;
  }

  std::optional<std::size_t> material(const BlendStruct& one) {
    if (!one || one.type() != "Material") return std::nullopt;
    if (const auto at = placeIn(materials_, one)) return at;
    materials_.push_back(one);
    scene_.materials_.push_back(detail::readMaterial(one, picture_));
    return materials_.size() - 1;
  }

  std::size_t picture(const BlendStruct& image) {
    if (const auto at = placeIn(images_, image)) return *at;
    images_.push_back(image);
    // Several in one: the parts of a picture in tiles. The first will do.
    const auto packs = image.list("packedfiles");
    const auto packed =
        packs.empty() ? image.to("packedfile") : packs.front().to("packedfile");
    const auto bytes = packed.bytes("data");
    const auto size =
        static_cast<std::size_t>(std::max(0.0, packed.number("size")));
    scene_.pictures_.push_back(
        {.name = image.name(),
         .path = image.text("name"),
         .packed = bytes.first(std::min(size, bytes.size())),
         .color = detail::isColor(image)});
    return images_.size() - 1;
  }

  void addCamera(const BlendStruct& camera, const std::string& name,
                 const affine& place) {
    constexpr int kUpward = 2;
    const float side = camera.value<int>("sensor_fit") == kUpward
                           ? camera.value<float>("sensor_y")
                           : camera.value<float>("sensor_x");
    const float lens = camera.value<float>("lens");
    scene_.cameras_.push_back(
        {.name = name,
         .place = kUpright * place,
         .across = lens > 0 ? 2 * std::atan(side / (2 * lens)) : 0,
         .near = camera.value<float>("clipsta"),
         .far = camera.value<float>("clipend")});
  }

  void addLight(const BlendStruct& light, const std::string& name,
                const affine& place) {
    struct Type {
      int code;
      Light::Kind kind;
      std::string_view size;
    };
    constexpr auto kTypes = std::to_array<Type>({
        {.code = 0, .kind = Light::Kind::kPoint, .size = "radius"},
        {.code = 1, .kind = Light::Kind::kSun, .size = "sun_angle"},
        {.code = 2, .kind = Light::Kind::kSpot, .size = "radius"},
        {.code = 4, .kind = Light::Kind::kArea, .size = "area_size"},
    });
    const auto type =
        std::ranges::find(kTypes, light.value<int>("type"), &Type::code);
    if (type == kTypes.end()) return;
    scene_.lights_.push_back(
        {.name = name,
         .kind = type->kind,
         .place = kUpright * place,
         .color = {light.value<float>("r"), light.value<float>("g"),
                   light.value<float>("b")},
         .power = light.value<float>(light.has("energy_new") ? "energy_new"
                                                             : "energy"),
         .size = light.value<float>(type->size),
         .cone = light.value<float>("spotsize")});
  }

  struct Key {
    BlendStruct mesh;
    std::optional<float> sharp;
    friend bool operator==(const Key&, const Key&) = default;
  };

  BlendScene& scene_;
  BlendStruct camera_;
  std::vector<BlendStruct> met_;
  std::vector<Key> meshes_; /**< What each of the scene's was read from. */
  std::vector<BlendStruct> materials_;
  std::vector<BlendStruct> images_;
  detail::PictureOf picture_ = [this](const BlendStruct& image) {
    return picture(image);
  };
};

BlendSceneResult BlendScene::open(Bytes file) {
  return BlendFile::open(std::move(file)).and_then(&BlendScene::of);
}

BlendSceneResult BlendScene::of(BlendFile file) {
  BlendScene made(std::move(file));
  SceneReader(made).read();
  return made;
}

}  // namespace owl::blend

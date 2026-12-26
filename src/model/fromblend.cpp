// SPDX-License-Identifier: BSD-3-Clause

#include "owl/model/fromblend.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "owl/blend/blendscene.h"
#include "owl/math/affine.h"
#include "owl/math/vec.h"
#include "owl/model/model.h"
#include "owl/model/scene.h"
#include "owl/pbr/pbr.h"

namespace owl::model {

namespace {

using blend::Amount;
using blend::Channel;
using blend::Painted;

/** A pane of glass keeps so much of its own color: what is behind it shows. */
constexpr float kPane = 0.18F;

std::uint32_t packed(vec3 way, int side = 0) {
  return owl::pbr::packed({way.x, way.y, way.z}, side);
}

/** Any way square to normal. */
vec3 across(vec3 normal) {
  const vec3 other = std::abs(normal.y) < 0.9F ? vec3{0, 1, 0} : vec3{1, 0, 0};
  return normalized(cross(other, normal));
}

/** One texel's number of a picture of another size, at the same place. */
class Sampled {
 public:
  Sampled(const Pixels& pixels, const Painted& painted)
      : pixels_(&pixels),
        channel_(static_cast<std::size_t>(painted.channel)),
        flipped_(painted.flipped) {}

  [[nodiscard]] std::byte at(std::uint32_t x, std::uint32_t y,
                             std::uint32_t width, std::uint32_t height) const {
    const std::size_t from =
        (std::size_t{y} * pixels_->height / height * pixels_->width) +
        (std::size_t{x} * pixels_->width / width);
    const std::byte code = pixels_->rgba[(from * 4) + channel_];
    return flipped_ ? ~code : code;
  }

 private:
  const Pixels* pixels_;
  std::size_t channel_;
  bool flipped_;
};

class Maker {
 public:
  Maker(const blend::BlendScene& from, const PictureTools& tools)
      : from_(from), tools_(tools), pixels_(from.pictures().size()) {}

  BlendMade make() {
    for (const auto& missed : from_.missed()) {
      made_.lacks.push_back(missed.name + ": " + missed.what);
    }
    for (const auto& material : from_.materials()) skin(material);
    for (const auto& thing : from_.things()) stand(thing);
    for (const auto& camera : from_.cameras()) {
      made_.scene.eyes.push_back({.name = camera.name,
                                  .place = camera.place,
                                  .across = camera.across,
                                  .near = camera.near,
                                  .far = camera.far});
    }
    for (const auto& light : from_.lights()) {
      if (light.kind != blend::Light::Kind::kSun) {
        made_.lacks.push_back(light.name + ": a light that is no sun");
        continue;
      }
      made_.scene.suns.push_back(
          {.place = light.place, .color = light.color, .power = light.power});
    }
    return std::move(made_);
  }

 private:
  /** Its pixels, read the first time; nullptr if they can't be. */
  const Pixels* pixelsOf(const std::optional<Painted>& painted) {
    if (!painted) return nullptr;
    auto& kept = pixels_[painted->picture];
    if (!kept.asked) {
      kept.asked = true;
      const auto& picture = from_.pictures()[painted->picture];
      auto read = tools_.read(picture);
      const bool whole =
          read && read->width > 0 && read->height > 0 &&
          read->rgba.size() == std::size_t{read->width} * read->height * 4;
      if (whole) {
        kept.pixels = std::move(*read);
      } else {
        made_.lacks.push_back(picture.name + ": " +
                              (read ? "no pixels" : read.error().message));
      }
    }
    return kept.pixels ? &*kept.pixels : nullptr;
  }

  /** The place in Scene::textures of the picture that make() is, made once for
   * each of what (its key). */
  template <typename Key, typename Make>
  std::optional<std::uint32_t> texture(std::map<Key, std::uint32_t>& known,
                                       const Key& key, const Make& make) {
    if (const auto found = known.find(key); found != known.end()) {
      return found->second;
    }
    Pixels pixels = make();
    TextureResult kept = tools_.keep ? tools_.keep(std::move(pixels))
                                     : Texture{.bytes = std::move(pixels.rgba),
                                               .width = pixels.width,
                                               .height = pixels.height};
    if (!kept) {
      made_.lacks.push_back("a texture: " + kept.error().message);
      return std::nullopt;
    }
    const auto at = static_cast<std::uint32_t>(made_.scene.textures.size());
    made_.scene.textures.push_back(std::move(*kept));
    known.emplace(key, at);
    return at;
  }

  using Source = std::tuple<std::size_t, Channel, bool>;
  static std::optional<Source> sourceOf(const Pixels* pixels,
                                        const std::optional<Painted>& painted) {
    return pixels == nullptr
               ? std::nullopt
               : std::optional(Source{painted->picture, painted->channel,
                                      painted->flipped});
  }

  void skin(const blend::Material& material) {
    Skin made{.name = material.name,
              .tint = material.color.value,
              .opaque = material.opacity.value,
              .rough = material.roughness.value,
              .metal = material.metalness.value,
              .bumps = material.bumps};
    const Pixels* const color = pixelsOf(material.color.painted);
    const Pixels* const opaque = pixelsOf(material.opacity.painted);
    if (color != nullptr || opaque != nullptr) {
      made.color = colorOf(material, color, opaque);
      made.clear = opaque != nullptr;
    }
    if (pixelsOf(material.normal) != nullptr) {
      made.normal = texture(plain_, material.normal->picture,
                            [&] { return *pixelsOf(material.normal); });
    }
    const Pixels* const rough = pixelsOf(material.roughness.painted);
    const Pixels* const metal = pixelsOf(material.metalness.painted);
    // A number it says texel by texel, and has none of: the plain one's.
    if (material.roughness.painted && rough == nullptr) made.rough = 0.5F;
    if (material.metalness.painted && metal == nullptr) made.metal = 0;
    if (rough != nullptr || metal != nullptr) {
      made.arm = armOf(material, rough, metal);
    }
    if (material.glass.value > 0.5F) {
      made.opaque = std::min(made.opaque, kPane);
    }
    const vec3 glow = material.glow.value;
    const float brightest = std::max({glow.x, glow.y, glow.z});
    if (material.glows > 0 && brightest > 0) {
      made.glow = material.glows * brightest;
      if (material.glow.painted || made.tint == vec3{}) {
        made.tint = glow / brightest;
      }
    }
    made.see_through = made.clear || made.opaque < 1;
    made_.scene.skins.push_back(std::move(made));
  }

  std::optional<std::uint32_t> colorOf(const blend::Material& material,
                                       const Pixels* color,
                                       const Pixels* opaque) {
    const auto of = sourceOf(opaque, material.opacity.painted);
    const auto key = std::pair(
        sourceOf(color, material.color.painted).transform([](const Source& s) {
          return std::get<0>(s);
        }),
        of);
    return texture(colors_, key, [&] {
      Pixels made = color != nullptr ? *color : *opaque;
      std::optional<Sampled> alpha;
      if (opaque != nullptr) alpha.emplace(*opaque, *material.opacity.painted);
      for (std::uint32_t y = 0; y < made.height; ++y) {
        for (std::uint32_t x = 0; x < made.width; ++x) {
          std::byte* const texel =
              &made.rgba[((std::size_t{y} * made.width) + x) * 4];
          // From the picture itself, before its colors go.
          texel[3] =
              alpha ? alpha->at(x, y, made.width, made.height) : std::byte{255};
          if (color == nullptr) std::fill_n(texel, 3, std::byte{255});
        }
      }
      return made;
    });
  }

  std::optional<std::uint32_t> armOf(const blend::Material& material,
                                     const Pixels* rough, const Pixels* metal) {
    const auto key = std::pair(sourceOf(rough, material.roughness.painted),
                               sourceOf(metal, material.metalness.painted));
    return texture(arms_, key, [&] {
      const auto area = [](const Pixels* of) {
        return of == nullptr ? 0 : std::uint64_t{of->width} * of->height;
      };
      const Pixels& size = area(rough) >= area(metal) ? *rough : *metal;
      Pixels made{.width = size.width, .height = size.height, .rgba = {}};
      made.rgba.assign(size.rgba.size(), std::byte{255});
      const auto fill = [&](const Pixels* from, const Amount& amount,
                            std::size_t channel) {
        if (from == nullptr) return;
        const Sampled sampled(*from, *amount.painted);
        for (std::uint32_t y = 0; y < made.height; ++y) {
          for (std::uint32_t x = 0; x < made.width; ++x) {
            made.rgba[(((std::size_t{y} * made.width) + x) * 4) + channel] =
                sampled.at(x, y, made.width, made.height);
          }
        }
      };
      fill(rough, material.roughness, 1);
      fill(metal, material.metalness, 2);
      return made;
    });
  }

  /** How a skin's pictures are laid on a mesh: as the first of them is. */
  [[nodiscard]] const Painted* laidBy(
      std::optional<std::size_t> material) const {
    if (!material) return nullptr;
    const blend::Material& of = from_.materials()[*material];
    for (const auto* painted :
         {&of.color.painted, &of.normal, &of.roughness.painted,
          &of.metalness.painted, &of.opacity.painted}) {
      if (*painted) return &**painted;
    }
    return nullptr;
  }

  void stand(const blend::Thing& from) {
    const auto [shape, middle] = shapeOf(from);
    if (made_.scene.shapes[shape].indices.empty()) return;
    Thing made{.name = from.name,
               .shape = shape,
               .place = from.place * affine{.at = middle},
               .wears = {}};
    for (const auto& which : from.wears) {
      made.wears.push_back(which.transform(
          [](std::size_t at) { return static_cast<std::uint32_t>(at); }));
    }
    made_.scene.things.push_back(std::move(made));
  }

  struct Known {
    std::uint32_t shape;
    vec3 middle; /**< The vertices are counted from here: finer so. */
  };

  /** from's mesh, once for all that wear the same. */
  Known shapeOf(const blend::Thing& from) {
    const auto key = std::pair(from.mesh, from.wears);
    if (const auto found = shapes_.find(key); found != shapes_.end()) {
      return found->second;
    }
    const blend::Mesh& mesh = from_.meshes()[from.mesh];
    vec3 low = mesh.at.front();
    vec3 high = low;
    for (const vec3 at : mesh.at) {
      for (std::size_t axis = 0; axis < 3; ++axis) {
        low[axis] = std::min(low[axis], at[axis]);
        high[axis] = std::max(high[axis], at[axis]);
      }
    }
    const vec3 middle = (low + high) / 2;
    const vec3 half = (high - low) / 2;
    Shape made{.name = mesh.name,
               .vertices = {},
               .indices = {},
               .reach = std::max({half.x, half.y, half.z, 1e-6F}),
               .parts = {}};
    for (const auto& part : mesh.parts) {
      const auto material =
          part.slot < from.wears.size() ? from.wears[part.slot] : std::nullopt;
      addPart(made, mesh, part, middle, laidBy(material));
    }
    const Known known{
        .shape = static_cast<std::uint32_t>(made_.scene.shapes.size()),
        .middle = middle};
    made_.scene.shapes.push_back(std::move(made));
    shapes_.emplace(key, known);
    return known;
  }

  static void addPart(Shape& into, const blend::Mesh& mesh,
                      const blend::Mesh::Part& part, vec3 middle,
                      const Painted* laid) {
    // Where each corner is on the pictures, their top at 0.
    const std::vector<vec2>* uvs = nullptr;
    if (!mesh.uvs.empty()) {
      const auto named = std::ranges::find(
          mesh.uvs, laid != nullptr ? laid->uvs : std::string{},
          &blend::UvMap::name);
      uvs = &(named == mesh.uvs.end() ? mesh.uvs.front() : *named).at;
    }
    const auto spot = [&](std::uint32_t corner) {
      if (uvs == nullptr) return vec2{};
      const vec2 uv =
          laid != nullptr ? laid->of((*uvs)[corner]) : (*uvs)[corner];
      return vec2{uv.x, 1 - uv.y};
    };
    constexpr float kFar = std::numeric_limits<float>::max();
    vec2 low{kFar, kFar};
    vec2 high{-kFar, -kFar};
    for (const std::uint32_t corner : part.corners) {
      const vec2 uv = spot(corner);
      low = {std::min(low.x, uv.x), std::min(low.y, uv.y)};
      high = {std::max(high.x, uv.x), std::max(high.y, uv.y)};
    }
    // As far from 0 as they are, whole turns of a picture are nothing.
    const vec2 turns{std::floor(low.x), std::floor(low.y)};
    const vec2 scale{std::max(high.x - low.x, 1e-6F),
                     std::max(high.y - low.y, 1e-6F)};
    Part made{.first = static_cast<std::uint32_t>(into.indices.size()),
              .count = static_cast<std::uint32_t>(part.corners.size()),
              .slot = static_cast<std::uint32_t>(part.slot),
              .scale = scale,
              .move = low - turns};

    // Each corner once, and the way along the picture there: that of the
    // triangles around it, each by its angle.
    struct Key {
      std::array<std::int16_t, 4> at;
      std::uint32_t normal;
      std::array<std::uint16_t, 2> uv;
      int side;
      auto operator<=>(const Key&) const = default;
    };
    struct Along {
      vec3 sum;
      vec3 normal;
    };
    std::map<Key, std::uint32_t> met;
    std::vector<Along> along;
    const auto first = static_cast<std::uint32_t>(into.vertices.size());
    const auto place = [&](float x) {
      return static_cast<std::int16_t>(
          std::lround(std::clamp(x / into.reach, -1.0F, 1.0F) * 32767));
    };
    const auto share = [](float x) {
      return static_cast<std::uint16_t>(
          std::lround(std::clamp(x, 0.0F, 1.0F) * 65535));
    };
    for (std::size_t i = 0; i + 2 < part.corners.size(); i += 3) {
      const arr3<std::uint32_t> corners{part.corners[i], part.corners[i + 1],
                                        part.corners[i + 2]};
      const arr3<vec3> at{mesh.at[corners[0]], mesh.at[corners[1]],
                          mesh.at[corners[2]]};
      const arr3<vec2> uv{spot(corners[0]), spot(corners[1]), spot(corners[2])};
      const vec3 a = at[1] - at[0];
      const vec3 b = at[2] - at[0];
      const vec2 s = uv[1] - uv[0];
      const vec2 t = uv[2] - uv[0];
      // The picture's right on the triangle; its rows go down, so what isn't
      // in a mirror there turns the other way round.
      const float turn = cross(s, t);
      const vec3 right =
          normalized(((a * t.y) - (b * s.y)) * (turn < 0 ? -1.0F : 1.0F));
      const int side = turn > 0 ? -1 : 1;
      for (std::size_t k = 0; k < 3; ++k) {
        const vec3 normal = normalized(mesh.normals[corners[k]]);
        const vec3 from = at[k] - middle;
        const Key key{
            .at = {place(from.x), place(from.y), place(from.z), 32767},
            .normal = packed(normal),
            .uv = {share((uv[k].x - low.x) / scale.x),
                   share((uv[k].y - low.y) / scale.y)},
            .side = side};
        const auto [found, fresh] = met.try_emplace(
            key, first + static_cast<std::uint32_t>(along.size()));
        if (fresh) {
          along.push_back({.sum = {}, .normal = normal});
          into.vertices.push_back(
              {.at = key.at, .normal = key.normal, .tangent = 0, .uv = key.uv});
        }
        const vec3 one = normalized(at[(k + 1) % 3] - at[k]);
        const vec3 two = normalized(at[(k + 2) % 3] - at[k]);
        const float angle = std::acos(std::clamp(dot(one, two), -1.0F, 1.0F));
        auto& sum = along[found->second - first].sum;
        sum = sum + (right * angle);
        into.indices.push_back(found->second);
      }
    }
    for (const auto& [key, vertex] : met) {
      const auto& [sum, normal] = along[vertex - first];
      const vec3 level = normalized(sum - (normal * dot(sum, normal)));
      into.vertices[vertex].tangent =
          packed(level == vec3{} ? across(normal) : level, key.side);
    }
    into.parts.push_back(made);
  }

  struct Read {
    bool asked = false;
    std::optional<Pixels> pixels;
  };

  const blend::BlendScene& from_;
  const PictureTools& tools_;
  BlendMade made_;
  std::vector<Read> pixels_;
  std::map<std::size_t, std::uint32_t> plain_; /**< The normals' pictures. */
  std::map<std::pair<std::optional<std::size_t>, std::optional<Source>>,
           std::uint32_t>
      colors_;
  std::map<std::pair<std::optional<Source>, std::optional<Source>>,
           std::uint32_t>
      arms_;
  std::map<std::pair<std::size_t, std::vector<std::optional<std::size_t>>>,
           Known>
      shapes_;
};

}  // namespace

BlendMade sceneOf(const blend::BlendScene& from, const PictureTools& pictures) {
  return Maker(from, pictures).make();
}

}  // namespace owl::model

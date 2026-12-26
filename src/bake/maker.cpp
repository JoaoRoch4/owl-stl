// SPDX-License-Identifier: BSD-3-Clause

#include "owl/bake/maker.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <map>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "blendfiles.h"
#include "owl/bake/bake.h"
#include "owl/bake/files.h"
#include "owl/bake/gltf.h"
#include "owl/bake/pictures.h"
#include "owl/bake/tree.h"
#include "owl/blend/blendscene.h"
#include "owl/image/image.h"
#include "owl/math/vec.h"
#include "owl/model/model.h"
#include "owl/pbr/pbr.h"

namespace owl::bake {

namespace {

using model::Model;
using model::Pictures;
using model::Vertex;

/** Of the model's longest side: the distances' cells, how far around it they
 * go and the most they say, and how near what darkens a crack is. */
constexpr float kCell = 1.0F / 80;
constexpr float kMargin = 1.0F / 16;
constexpr float kFurthest = 1.0F / 8;
constexpr float kShade = 0.203125F;
/** The pictures': a phone's screen shows no more, but from a hand away. */
constexpr int kSide = 2048;
/** Shades are soft: half the pictures' side is plenty. */
constexpr int kOcclusionSide = 1024;

std::unexpected<Error> failed(std::string why) {
  return std::unexpected(Error{.message = std::move(why)});
}

/** A picture out of a glTF, called of in an error. */
PixelsResult pictureOf(const Bytes& file, const std::string& of) {
  // An EXR's numbers as they are: Poly Haven's have the 8-bit pictures' own,
  // the colors' too.
  return readPicture(file).transform_error([&](const Error& error) {
    return Error{.message = of + ": " + error.message};
  });
}

std::uint32_t packed(vec3 way, int side = 0) {
  return owl::pbr::packed({way.x, way.y, way.z}, side);
}

/** Puts mesh in the middle of the world, its longest side level and across,
 * longest long; half of each of its sides. */
vec3 settle(Mesh& mesh, float longest) {
  vec3 low = mesh.corners.front().at;
  vec3 high = low;
  for (const Corner& corner : mesh.corners) {
    for (std::size_t axis = 0; axis < 3; ++axis) {
      low[axis] = std::min(low[axis], corner.at[axis]);
      high[axis] = std::max(high[axis], corner.at[axis]);
    }
  }
  const vec3 middle = (low + high) / 2;
  vec3 half = (high - low) / 2;
  const bool turn = half.z > half.x;
  // A quarter turn about y: z comes to x.
  const auto turned = [&](vec3 v) { return turn ? vec3{v.z, v.y, -v.x} : v; };
  if (turn) half = {half.z, half.y, half.x};
  const float scale = longest / 2 / std::max({half.x, half.y, half.z});
  for (Corner& corner : mesh.corners) {
    corner.at = turned(corner.at - middle) * scale;
    corner.normal = turned(corner.normal);
    corner.tangent = turned(corner.tangent);
  }
  return half * scale;
}

/** How opaque a pane of glass is, where its picture doesn't say. */
constexpr float kPane = 0.18F;

/** How opaque each corner is: the see-through picture's alpha there. One with
 * no alpha at all, as a JPEG, is of glass. */
Result<std::vector<float>> opacityOf(const Mesh& mesh) {
  std::vector<float> opaque(mesh.corners.size(), 1.0F);
  if (mesh.see_through.empty()) return opaque;
  const auto picture =
      pictureOf(mesh.see_through_color, "the see-through picture");
  if (!picture) return std::unexpected(picture.error());
  const auto texel = [](float at, int side) {
    return std::clamp(static_cast<int>(at * static_cast<float>(side)), 0,
                      side - 1);
  };
  for (const std::uint32_t i : mesh.see_through) {
    const vec2 uv = mesh.corners[i].uv;
    const std::byte* const row =
        picture->row(texel(uv.y, picture->size.height));
    const auto x = static_cast<std::size_t>(texel(uv.x, picture->size.width));
    opaque[i] =
        static_cast<float>(std::to_integer<int>(row[(x * 4) + 3])) / 255;
  }
  if (std::ranges::all_of(mesh.see_through,
                          [&](std::uint32_t i) { return opaque[i] == 1.0F; })) {
    for (const std::uint32_t i : mesh.see_through) opaque[i] = kPane;
  }
  return opaque;
}

/** Each corner once, in the order the triangles meet them. */
void fill(Model& model, const Mesh& mesh, std::span<const float> opaque) {
  const auto code = [](float x, float whole) {
    return std::lround(std::clamp(x, -1.0F, 1.0F) * whole);
  };
  std::map<std::tuple<std::array<std::int16_t, 4>, std::uint32_t, std::uint32_t,
                      std::array<std::uint16_t, 2>>,
           std::uint32_t>
      met;
  const auto add = [&](std::uint32_t i) {
    const Corner& corner = mesh.corners[i];
    const auto place = [&](float x) {
      return static_cast<std::int16_t>(code(x / model.reach, 32767));
    };
    const auto spot = [&](float x) {
      return static_cast<std::uint16_t>(code(std::max(x, 0.0F), 65535));
    };
    const Vertex vertex{
        .at = {place(corner.at.x), place(corner.at.y), place(corner.at.z),
               static_cast<std::int16_t>(code(opaque[i], 32767))},
        .normal = packed(corner.normal),
        .tangent = packed(corner.tangent, corner.side < 0 ? -1 : 1),
        .uv = {spot(corner.uv.x), spot(corner.uv.y)}};
    const auto [found, fresh] =
        met.try_emplace({vertex.at, vertex.normal, vertex.tangent, vertex.uv},
                        static_cast<std::uint32_t>(model.vertices.size()));
    if (fresh) model.vertices.push_back(vertex);
    model.indices.push_back(found->second);
  };
  std::ranges::for_each(mesh.opaque, add);
  model.opaque = static_cast<std::uint32_t>(model.indices.size());
  std::ranges::for_each(mesh.see_through, add);
}

/** What a material's pictures are made from: arm has the roughness in its green
 * and the metalness in its blue. */
struct Sources {
  owl::image::Pixels color;
  owl::image::Pixels normal;
  owl::image::Pixels arm;
  float rough = 1; /**< Times the picture's. */
  float metal = 1;
};

Result<Sources> sourcesOf(const Material& material) {
  auto color = pictureOf(material.color, "the color");
  if (!color) return std::unexpected(color.error());
  auto normal = pictureOf(material.normal, "the normals");
  if (!normal) return std::unexpected(normal.error());
  auto arm = pictureOf(material.rough_metal, "the roughness");
  if (!arm) return std::unexpected(arm.error());
  return Sources{.color = std::move(*color),
                 .normal = std::move(*normal),
                 .arm = std::move(*arm),
                 .rough = material.rough,
                 .metal = material.metal};
}

/**
 * The three pictures a material is drawn with, as KTX2 files: color, normal and
 * arm, three numbers in one. open is its ambient occlusion, side x side
 * of it; then come the roughness and, of a model, the metalness. Of a wall,
 * which is of no metal, the height (relief's).
 */
PicturesResult picturesOf(Sources from, std::span<const float> open, int side,
                          const Relief* relief = nullptr) {
  auto color = noLarger(std::move(from.color), kSide);
  const auto normal = noLarger(std::move(from.normal), kSide);
  auto arm = noLarger(std::move(from.arm), kSide);
  // How opaque it is went to the corners (opacityOf()).
  for (int y = 0; y < color.size.height; ++y) {
    const std::span row(color.row(y),
                        static_cast<std::size_t>(color.size.width) * 4);
    for (std::size_t i = 3; i < row.size(); i += 4) row[i] = std::byte{255};
  }
  const auto code = [](float x) {
    return static_cast<std::byte>(std::lround(std::clamp(x, 0.0F, 1.0F) * 255));
  };
  const auto number = [](std::byte from) {
    return static_cast<float>(std::to_integer<int>(from)) / 255;
  };
  for (int y = 0; y < arm.size.height; ++y) {
    std::byte* const row = arm.row(y);
    for (int x = 0; x < arm.size.width; ++x) {
      // The same place in a picture of another size.
      const auto within = [&](int its) {
        return (static_cast<std::size_t>(y * its / arm.size.height) *
                static_cast<std::size_t>(its)) +
               static_cast<std::size_t>(x * its / arm.size.width);
      };
      std::byte* const texel = row + (static_cast<std::size_t>(x) * 4);
      texel[0] = code(open[within(side)]);
      texel[1] = code(number(texel[1]) * from.rough);
      texel[2] = code(relief != nullptr ? relief->heights[within(relief->side)]
                                        : number(texel[2]) * from.metal);
    }
  }
  Pictures made;
  const auto put = [](Bytes& into, const owl::image::Pixels& pixels) -> Done {
    return textureOf(pixels).transform(
        [&](Bytes ktx2) { into = std::move(ktx2); });
  };
  return put(made.color, color)
      .and_then([&] { return put(made.normal, normal); })
      .and_then([&] { return put(made.arm, arm); })
      .transform([&] { return std::move(made); });
}

/** A picture of heights, all but its few extremes from 0 to 1. */
Result<Relief> reliefOf(const Bytes& file, const std::string& name,
                        float deep) {
  auto read = pictureOf(file, name);
  if (!read) return std::unexpected(read.error());
  if (read->size.width != read->size.height) {
    return failed(name + " isn't square");
  }
  const auto picture = noLarger(std::move(*read), kSide);
  Relief relief{.heights = {}, .side = picture.size.width, .deep = deep};
  for (int y = 0; y < relief.side; ++y) {
    for (int x = 0; x < relief.side; ++x) {
      relief.heights.push_back(static_cast<float>(std::to_integer<int>(
          picture.row(y)[static_cast<std::size_t>(x) * 4])));
    }
  }
  std::vector<float> sorted = relief.heights;
  std::ranges::sort(sorted);
  const float low = sorted[sorted.size() / 200];
  const float high = sorted[sorted.size() - 1 - (sorted.size() / 200)];
  for (float& height : relief.heights) {
    height =
        std::clamp((height - low) / std::max(high - low, 1.0F), 0.0F, 1.0F);
  }
  return relief;
}

}  // namespace

model::ModelResult makeModel(const std::filesystem::path& gltf, float longest) {
  if (!(longest > 0)) return failed("a model is longer than nothing");
  auto mesh =
      Gltf::open(gltf).and_then([](const Gltf& file) { return file.mesh(); });
  if (!mesh) return std::unexpected(mesh.error());
  const vec3 half = settle(*mesh, longest);
  const auto opaque = opacityOf(*mesh);
  if (!opaque) return std::unexpected(opaque.error());
  const Tree tree(trianglesOf(*mesh));
  Model made{.vertices = {},
             .indices = {},
             .opaque = 0,
             .reach = std::max({half.x, half.y, half.z}),
             .skin = model::Solid(
                 model::distancesOf(tree, half,
                                    {.cell = longest * kCell,
                                     .margin = longest * kMargin,
                                     .furthest = longest * kFurthest})),
             .pictures = {}};
  fill(made, *mesh, *opaque);
  auto pictures = sourcesOf(mesh->material).and_then([&](Sources sources) {
    return picturesOf(
        std::move(sources),
        occlusionOf(*mesh, tree, kOcclusionSide, longest * kShade),
        kOcclusionSide);
  });
  if (!pictures) return std::unexpected(pictures.error());
  made.pictures = std::move(*pictures);
  return made;
}

PicturesResult makeMaterial(const std::filesystem::path& gltf,
                            const std::filesystem::path& heights, float deep) {
  if (!(deep > 0)) return failed("a relief is deeper than nothing");
  const auto material = Gltf::open(gltf).and_then(
      [](const Gltf& file) { return file.material(); });
  if (!material) return std::unexpected(material.error());
  const auto relief = readFile(heights).and_then([&](const Bytes& file) {
    return reliefOf(file, heights.string(), deep);
  });
  if (!relief) return std::unexpected(relief.error());
  return sourcesOf(*material).and_then([&](Sources sources) {
    return picturesOf(std::move(sources), occlusionOf(*relief), relief->side,
                      &*relief);
  });
}

PicturesResult makeMaterial(const std::filesystem::path& path, float deep) {
  if (!(deep > 0)) return failed("a relief is deeper than nothing");
  const auto from = openBlend(path);
  if (!from) return std::unexpected(from.error());
  const auto material =
      std::ranges::find_if(from->materials(), [](const blend::Material& one) {
        return one.color.painted && one.normal && one.roughness.painted &&
               one.height;
      });
  if (material == from->materials().end()) {
    return failed(path.string() +
                  ": no material with pictures of its color, normals, "
                  "roughness and height");
  }
  const auto file = [&](const blend::Painted& painted) {
    return fileOf(from->pictures()[painted.picture], path);
  };
  const auto read = [&](const blend::Painted& painted) {
    return file(painted).and_then([&](const Bytes& bytes) {
      return pictureOf(bytes, from->pictures()[painted.picture].name);
    });
  };
  const auto relief = file(*material->height).and_then([&](const Bytes& bytes) {
    return reliefOf(bytes, from->pictures()[material->height->picture].name,
                    deep);
  });
  if (!relief) return std::unexpected(relief.error());
  auto color = read(*material->color.painted);
  if (!color) return std::unexpected(color.error());
  auto normal = read(*material->normal);
  if (!normal) return std::unexpected(normal.error());
  auto arm = read(*material->roughness.painted);
  if (!arm) return std::unexpected(arm.error());
  // The roughness may be any of its channels, or 1 less it.
  const auto channel =
      static_cast<std::size_t>(material->roughness.painted->channel);
  const bool flipped = material->roughness.painted->flipped;
  for (int y = 0; y < arm->size.height; ++y) {
    std::byte* const row = arm->row(y);
    for (int x = 0; x < arm->size.width; ++x) {
      std::byte* const texel = row + (static_cast<std::size_t>(x) * 4);
      texel[1] = flipped ? ~texel[channel] : texel[channel];
    }
  }
  return picturesOf({.color = std::move(*color),
                     .normal = std::move(*normal),
                     .arm = std::move(*arm)},
                    occlusionOf(*relief), relief->side, &*relief);
}

}  // namespace owl::bake

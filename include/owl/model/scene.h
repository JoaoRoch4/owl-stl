// SPDX-License-Identifier: BSD-3-Clause
// owl::model::Scene: many things in one .owl3 file, each with its own shape,
// place and skin (the user, 2026-12-26: "já faz o app e a STL entender o que é
// um arquivo .blend", "vai servir para a gente fazer vários aplicativos e game
// engine também"). owl::model::Model is one thing alone, with a surface for
// others to land on. No Qt and no library; owl::pbr draws it.
#ifndef OWL_MODEL_SCENE_H
#define OWL_MODEL_SCENE_H

#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "owl/math/affine.h"
#include "owl/math/vec.h"
#include "owl/model/model.h"
#include "owl/model/solid.h"

namespace owl::model {

using math::affine;
using math::vec2;

/** Pixels: RGBA, 8 bits a channel, not multiplied by their alpha, rows from
 * the top. */
struct Pixels {
  std::uint32_t width = 0;
  std::uint32_t height = 0;
  Bytes rgba;
};

/** A picture for the GPU: a KTX2 file, or, with a size, pixels as they are. */
struct Texture {
  Bytes bytes;
  std::uint32_t width = 0;
  std::uint32_t height = 0;
};

/** What a surface is: owl::pbr::Item's numbers, and its pictures, each one of
 * Scene::textures. */
struct Skin {
  std::string name;
  vec3 tint{1, 1, 1}; /**< Times the picture's color; light, not its code. */
  float opaque = 1;
  float rough = 0.5F; /**< Times the picture's green. */
  float metal = 0;    /**< Times its blue. */
  float glow = 0;
  float bumps = 1;
  bool clear = false; /**< The color's alpha says how opaque each texel is. */
  bool see_through = false; /**< Any of it is: drawn after the others. */
  std::optional<std::uint32_t> color{};
  std::optional<std::uint32_t> normal{};
  std::optional<std::uint32_t> arm{};
};

/** Triangles that wear one skin. */
struct Part {
  std::uint32_t first = 0; /**< Of Shape::indices. */
  std::uint32_t count = 0;
  std::uint32_t slot = 0; /**< Of Thing::wears. */
  /** A Vertex's uv, 0 to 1, times scale and more by move: past 1, the
   * pictures repeat. */
  vec2 scale{1, 1};
  vec2 move{};
};

struct Shape {
  std::string name;
  std::vector<Vertex> vertices;
  std::vector<std::uint32_t> indices;
  float reach = 1; /**< What a Vertex's 1 is. */
  std::vector<Part> parts;
};

/** A shape that stands somewhere. */
struct Thing {
  std::string name;
  std::uint32_t shape = 0;
  affine place;
  /** One of Scene::skins for each slot; none is plain gray. */
  std::vector<std::optional<std::uint32_t>> wears;
};

/** A camera: it looks along its place's -z, y up. */
struct Eye {
  std::string name;
  affine place;
  float across = 0; /**< The angle its longest side sees, in radians. */
  float near = 0;
  float far = 0;
};

/** A sun: it shines along its place's -z. */
struct Sun {
  affine place;
  vec3 color{1, 1, 1};
  float power = 0;
};

class Scene;
/** A scene, or why it couldn't be read or made. */
using SceneResult = Result<Scene>;

/** All of it, y up, in meters if its maker's units were. */
class Scene {
 public:
  std::vector<Shape> shapes;
  std::vector<Texture> textures;
  std::vector<Skin> skins;
  std::vector<Thing> things;
  std::vector<Eye> eyes; /**< The one it was left on first. */
  std::vector<Sun> suns;
  /** What things land on, of all of it, if it was worked out (solidOf()). */
  std::optional<Solid::Grid> solid;

  /** The corners of the box all of it is in; nothing if it is empty. */
  struct Box {
    vec3 low;
    vec3 high;
    [[nodiscard]] vec3 middle() const { return (low + high) / 2; }
    [[nodiscard]] vec3 half() const { return (high - low) / 2; }
  };
  [[nodiscard]] std::optional<Box> box() const;
  [[nodiscard]] std::size_t triangles() const; /**< As many as are drawn. */

  /** Whether file is a .owl3 with a scene in it (Model has the others). */
  [[nodiscard]] static bool looksLike(std::span<const std::byte> file);
  /** One that bytes() made. What names something it doesn't have is an error:
   * the GPU would read past it. */
  [[nodiscard]] static SceneResult read(std::span<const std::byte> file);
  [[nodiscard]] Bytes bytes() const;
};

/** How finely solidOf() works, of the scene's longest side. */
struct SolidDetail {
  int cells = 80; /**< So many along it. */
  int ways = 32;  /**< Fineness::ways. */
};
/** What things land on, of all of scene's triangles that aren't see-through;
 * nothing if there are none. On every core: a moment, or minutes if fine. */
[[nodiscard]] std::optional<Solid::Grid> solidOf(const Scene& scene,
                                                 SolidDetail detail = {});

}  // namespace owl::model

#endif  // OWL_MODEL_SCENE_H

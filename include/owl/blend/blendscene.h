// SPDX-License-Identifier: BSD-3-Clause
// owl::blend: what a .blend file has in it, for something to draw: its meshes
// in triangles, what they wear, where they stand, the camera and the lights.
// All of it is y up, as glTF and OpenGL: Blender's is z up.
//
// Blender works some things out only when it opens a file. What this can't do
// (most modifiers, curves, text, another file's objects) is in missed(), by
// name: in Blender, "Convert to mesh" makes each of them a plain one.
#ifndef OWL_BLEND_BLENDSCENE_H
#define OWL_BLEND_BLENDSCENE_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "owl/blend/blendfile.h"
#include "owl/math/affine.h"
#include "owl/math/vec.h"

namespace owl::blend {

using math::affine;
using math::arr3;
using math::vec2;
using math::vec3;

/** An image: a file beside the .blend, or one inside it. */
struct Picture {
  std::string name;
  /** As Blender has it: "//" ahead is the .blend's own folder. */
  std::string path;
  /** Its whole file (a PNG, a JPEG…), if it was packed in the .blend; it lives
   * as long as the BlendScene. */
  std::span<const std::byte> packed;
  bool color = true; /**< In the screen's curve; not so, only numbers. */
};

/** Which of a picture's numbers one that is a single one is read from. */
enum class Channel : std::uint8_t { kRed, kGreen, kBlue, kAlpha };

/** A picture on a surface. */
struct Painted {
  std::size_t picture = 0; /**< In pictures(). */
  Channel channel = Channel::kRed;
  bool flipped = false; /**< 1 less what it says. */
  /** From the corner's uv to the picture's: scaled, turned (counterclockwise,
   * in radians) and moved. */
  vec2 scale{1, 1};
  float turn = 0;
  vec2 move{};
  std::string uvs{}; /**< The UvMap it is laid by; empty: the mesh's own. */

  /** uv on the picture, where (0, 0) is its bottom left, as Blender's. */
  [[nodiscard]] vec2 of(vec2 uv) const;
};

/** A number of a surface, or the picture that says it texel by texel. */
struct Amount {
  float value = 0;
  std::optional<Painted> painted{};
};
struct Tint {
  vec3 value{}; /**< Light, not in the screen's curve. */
  std::optional<Painted> painted{};
};

/** What a surface is: the Principled BSDF's main inputs. */
struct Material {
  std::string name;
  Tint color{.value = {0.8F, 0.8F, 0.8F}, .painted = {}};
  Amount roughness{.value = 0.5F, .painted = {}};
  Amount metalness{};
  Amount opacity{.value = 1, .painted = {}};
  Amount glass{}; /**< How much light goes through: 1 is clear glass. */
  Tint glow{};    /**< The light it gives. */
  float glows = 0;
  std::optional<Painted> normal{}; /**< OpenGL's: green is up. */
  float bumps = 1;                 /**< How much of normal. */
  std::optional<Painted> height{}; /**< A Bump node's, or what displaces it. */
  bool one_sided = false;
};

/** Where on the pictures each corner is. */
struct UvMap {
  std::string name;
  std::vector<vec2> at; /**< (0, 0) is their bottom left. */
};

/** A shape of triangles, in a space of its own. Its corners are Blender's, each
 * face with its own: those that are the same in all are still apart. */
struct Mesh {
  /** Triangles that wear one material: of Thing::wears, the slot-th. */
  struct Part {
    std::size_t slot = 0;
    std::vector<std::uint32_t> corners; /**< Three each, counterclockwise. */
  };
  std::string name;
  std::vector<vec3> at;
  std::vector<vec3> normals;
  std::vector<UvMap> uvs; /**< The one in use first. */
  std::vector<Part> parts;
};

/** A mesh that stands somewhere. A collection's instance is one for each. */
struct Thing {
  std::string name;
  std::size_t mesh = 0; /**< In meshes(). */
  affine place;         /**< From the mesh's space to the world's. */
  /** For each slot, one of materials(), or none: Blender's plain gray. */
  std::vector<std::optional<std::size_t>> wears;
};

/** It looks along its place's -z, y up. */
struct Camera {
  std::string name;
  affine place;
  float across = 0; /**< The angle its picture's longest side sees, radians. */
  float near = 0;
  float far = 0;
};

struct Light {
  enum class Kind : std::uint8_t { kPoint, kSun, kSpot, kArea };
  std::string name;
  Kind kind = Kind::kPoint;
  affine place; /**< It shines along its -z. */
  vec3 color{1, 1, 1};
  float power = 0; /**< Watts; a sun's, watts a square meter. */
  float size = 0;  /**< A point's radius, an area's side, a sun's angle. */
  float cone = 0;  /**< A spot's whole angle, in radians. */
};

/** What is behind everything, and lights it. */
struct World {
  vec3 color; /**< Times strength. */
  float strength = 1;
  std::optional<std::size_t> picture{}; /**< All around: equirectangular. */
};

/** Something the file has that isn't in what was read. */
struct Missed {
  std::string name; /**< The object. */
  std::string what; /**< "modifier Array", "curve"… */
};

class BlendScene;
/** A scene, or why it couldn't be read. */
using BlendSceneResult = Result<BlendScene>;

/** The scene a .blend was left on. */
class BlendScene {
 public:
  [[nodiscard]] static BlendSceneResult open(Bytes file);
  [[nodiscard]] static BlendSceneResult of(BlendFile file);

  [[nodiscard]] const BlendFile& file() const OWL_LIFETIMEBOUND {
    return file_;
  }
  [[nodiscard]] const std::vector<Mesh>& meshes() const OWL_LIFETIMEBOUND {
    return meshes_;
  }
  [[nodiscard]] const std::vector<Material>& materials() const
      OWL_LIFETIMEBOUND {
    return materials_;
  }
  [[nodiscard]] const std::vector<Picture>& pictures() const OWL_LIFETIMEBOUND {
    return pictures_;
  }
  [[nodiscard]] const std::vector<Thing>& things() const OWL_LIFETIMEBOUND {
    return things_;
  }
  /** The scene's own first. */
  [[nodiscard]] const std::vector<Camera>& cameras() const OWL_LIFETIMEBOUND {
    return cameras_;
  }
  [[nodiscard]] const std::vector<Light>& lights() const OWL_LIFETIMEBOUND {
    return lights_;
  }
  [[nodiscard]] const World& world() const OWL_LIFETIMEBOUND { return world_; }
  [[nodiscard]] const std::vector<Missed>& missed() const OWL_LIFETIMEBOUND {
    return missed_;
  }

 private:
  friend class SceneReader;
  explicit BlendScene(BlendFile file) : file_(std::move(file)) {}

  BlendFile file_;
  std::vector<Mesh> meshes_;
  std::vector<Material> materials_;
  std::vector<Picture> pictures_;
  std::vector<Thing> things_;
  std::vector<Camera> cameras_;
  std::vector<Light> lights_;
  World world_;
  std::vector<Missed> missed_;
};

}  // namespace owl::blend

#endif  // OWL_BLEND_BLENDSCENE_H

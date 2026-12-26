// SPDX-License-Identifier: BSD-3-Clause
// owl::bake: a glTF read, as Blender and Poly Haven write it (.gltf and .bin
// apart), with no Qt.
#ifndef OWL_BAKE_GLTF_H
#define OWL_BAKE_GLTF_H

#include <cstdint>
#include <filesystem>
#include <memory>
#include <vector>

#include "owl/math/vec.h"
#include "owl/model/model.h"

namespace owl::bake {

using math::arr3;
using math::vec2;
using math::vec3;
using model::Bytes;
using model::Error;
using model::Result;

/** What a surface is: its pictures, as their files hold them. */
struct Material {
  Bytes color;
  Bytes normal;
  Bytes rough_metal; /**< Green and blue, as glTF has them. */
  float rough = 1;   /**< Times the picture's. */
  float metal = 1;
};

/** A triangle's corner. */
struct Corner {
  vec3 at;
  vec3 normal;
  vec3 tangent;
  float side = 1; /**< The bitangent: cross(normal, tangent) times this. */
  vec2 uv;        /**< (0, 0) is the pictures' top left. */
};

/** A mesh with its material; y up. */
struct Mesh {
  std::vector<Corner> corners;
  std::vector<std::uint32_t> opaque;      /**< Three corners a triangle. */
  std::vector<std::uint32_t> see_through; /**< The same, of alphaMode BLEND. */
  Material material;                      /**< The opaque triangles'. */
  Bytes see_through_color; /**< Its alpha is how opaque that is. */
};

class Gltf;
/** A glTF, or why it couldn't be read. */
using GltfResult = Result<Gltf>;
/** Its mesh, or what it lacks. */
using MeshResult = Result<Mesh>;
/** Its material, or what it lacks. */
using MaterialResult = Result<Material>;

/** One .gltf, its .bin and what they say. */
class Gltf {
 public:
  [[nodiscard]] static GltfResult open(const std::filesystem::path& path);
  Gltf(Gltf&&) noexcept;
  Gltf& operator=(Gltf&&) noexcept;
  Gltf(const Gltf&) = delete;
  Gltf& operator=(const Gltf&) = delete;
  ~Gltf();

  /**
   * The one mesh it has, with normals, tangents and one picture for each
   * thing. A glTF can't name an EXR (the user, 2026-12-26: "é para usar EXR"):
   * one of a picture's name, beside it, is read in its place.
   */
  [[nodiscard]] MeshResult mesh() const;
  /** The first material, whatever wears it. */
  [[nodiscard]] MaterialResult material() const;

 private:
  class Reader;
  explicit Gltf(std::unique_ptr<Reader> reader);
  std::unique_ptr<Reader> reader_;
};

}  // namespace owl::bake

#endif  // OWL_BAKE_GLTF_H

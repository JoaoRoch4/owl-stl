// SPDX-License-Identifier: BSD-3-Clause
// owl::model: a model in one file, the .owl3 (the user, 2026-12-26: "Tem como
// compilar um modelo completo para só 1 arquivo?", "Nomeia owl3"), with no Qt
// ("reescreve sem a biblioteca do Qt ... eu queria que ficasse dentro da STL").
// owl::bake makes it from a glTF; owl::pbr draws it.
#ifndef OWL_MODEL_MODEL_H
#define OWL_MODEL_MODEL_H

#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>
#include <string>
#include <vector>

#include "owl/model/solid.h"
#include "owl/pbr/pbr.h"

namespace owl::model {

/** A file's bytes. */
using Bytes = std::vector<std::byte>;
/** A mesh's corner, as the GPU reads it. */
using Vertex = owl::pbr::Vertex;

/** What went wrong, in words. */
struct Error {
  std::string message;
};
/** What can fail: a T, or the Error why not. */
template <typename T>
using Result = std::expected<T, Error>;

struct Model;
/** A model, or why it couldn't be read or made. */
using ModelResult = Result<Model>;

/** A material's pictures, each a whole KTX2 file. */
struct Pictures {
  Bytes color;  /**< In the screen's curve. */
  Bytes normal; /**< x along the picture, y up it. */
  Bytes arm;    /**< Ambient occlusion, roughness and metalness. */
};

/**
 * A model ready to be drawn: one mesh in the middle of the world, y up, with
 * its material's pictures and the surface things land on.
 */
struct Model {
  std::vector<Vertex> vertices; /**< In reach's units. */
  /** Three a triangle, counterclockwise from outside; the see-through ones
   * last. */
  std::vector<std::uint32_t> indices;
  std::uint32_t opaque = 0; /**< How many of the indices aren't see-through. */
  float reach = 1;          /**< Half its longest side. */
  Solid skin;
  Pictures pictures; /**< Empty where something else dresses it. */

  /** Whether file starts as a .owl3 does. */
  [[nodiscard]] static bool looksLike(std::span<const std::byte> file);
  /**
   * The model of a file bytes() made. One that is broken, cut short, of another
   * version, or that has a triangle on a vertex it doesn't have is an error:
   * the GPU would read past the vertices.
   */
  [[nodiscard]] static ModelResult read(std::span<const std::byte> file);
  /** The .owl3 file. Its numbers are rounded to 16 bits: read() gives nearly
   * the same model. */
  [[nodiscard]] Bytes bytes() const;
};

}  // namespace owl::model

#endif  // OWL_MODEL_MODEL_H

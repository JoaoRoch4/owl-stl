// SPDX-License-Identifier: BSD-3-Clause

// owl::model: a surface for something to land on.
#ifndef OWL_MODEL_SOLID_H
#define OWL_MODEL_SOLID_H

#include <cstdint>
#include <vector>

#include "owl/attributes.h"
#include "owl/math/vec.h"

namespace owl::model {

using math::arr3;
using math::vec3;

/**
 * A model's skin, for things to land on: how far each point of a grid around it
 * is from the skin, negative inside. Baked with the model (owl::bake), in the
 * model's own space.
 */
class Solid {
 public:
  struct Grid {
    arr3<std::uint32_t> size{}; /**< Points along x, y and z. */
    vec3 first;                 /**< Where the first of them is. */
    float cell = 0;             /**< From one to the next. */
    std::vector<float> away;    /**< By z, then y, then x. */
  };

  /** grid has at least two points a side, and all its distances. */
  explicit Solid(Grid grid);

  /** How far at is from the skin; past the grid, at most that far. */
  [[nodiscard]] float outside(vec3 at) const;
  /** The way out from there. */
  [[nodiscard]] vec3 outward(vec3 at) const;

  [[nodiscard]] const Grid& grid() const OWL_LIFETIMEBOUND { return grid_; }

 private:
  /** The distance at a point within the grid, between its eight neighbors'. */
  [[nodiscard]] float between(vec3 at) const;
  [[nodiscard]] vec3 within(vec3 at) const;

  Grid grid_;
};

}  // namespace owl::model

#endif  // OWL_MODEL_SOLID_H

// SPDX-License-Identifier: BSD-3-Clause

#include "owl/model/solid.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <utility>

#include "owl/math/vec.h"

namespace owl::model {

Solid::Solid(Grid grid) : grid_(std::move(grid)) {
  assert(std::ranges::min(grid_.size) >= 2);
  assert(grid_.away.size() ==
         std::size_t{grid_.size[0]} * grid_.size[1] * grid_.size[2]);
}

vec3 Solid::within(vec3 at) const {
  for (std::size_t axis = 0; axis < 3; ++axis) {
    const float first = grid_.first[axis];
    const float last =
        first + grid_.cell * static_cast<float>(grid_.size.at(axis) - 1);
    at[axis] = std::clamp(at[axis], first, last);
  }
  return at;
}

float Solid::between(vec3 at) const {
  arr3<std::size_t> low{};
  arr3<float> part{};
  for (std::size_t axis = 0; axis < 3; ++axis) {
    const float place = (at[axis] - grid_.first[axis]) / grid_.cell;
    // The last point has no next one: its cell is the one before.
    const float cell = std::clamp(std::floor(place), 0.0F,
                                  static_cast<float>(grid_.size.at(axis) - 2));
    low.at(axis) = static_cast<std::size_t>(cell);
    part.at(axis) = place - cell;
  }
  const std::size_t row = grid_.size[0];
  const std::size_t layer = row * grid_.size[1];
  const std::size_t base = (low[2] * layer) + (low[1] * row) + low[0];
  const auto along_x = [&](std::size_t from) {
    return std::lerp(grid_.away[from], grid_.away[from + 1], part[0]);
  };
  const auto along_y = [&](std::size_t from) {
    return std::lerp(along_x(from), along_x(from + row), part[1]);
  };
  return std::lerp(along_y(base), along_y(base + layer), part[2]);
}

float Solid::outside(vec3 at) const {
  const vec3 inner = within(at);
  return between(inner) + length(at - inner);
}

vec3 Solid::outward(vec3 at) const {
  // Past the grid, the way from it; within, where the distance grows most.
  const vec3 inner = within(at);
  if (const vec3 past = at - inner; dot(past, past) > 1e-8F) {
    return normalized(past);
  }
  vec3 uphill;
  for (std::size_t axis = 0; axis < 3; ++axis) {
    vec3 step;
    step[axis] = grid_.cell / 2;
    uphill[axis] = between(within(at + step)) - between(within(at - step));
  }
  // Deep inside, or halfway between two walls, no way is better: up.
  return dot(uphill, uphill) > 1e-10F ? normalized(uphill) : vec3{0, 1, 0};
}

}  // namespace owl::model

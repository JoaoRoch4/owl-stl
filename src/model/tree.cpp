// SPDX-License-Identifier: BSD-3-Clause

#include "owl/model/tree.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

#include "owl/async/all_cores.h"
#include "owl/math/vec.h"
#include "owl/model/solid.h"

namespace owl::model {

namespace {

constexpr float kFar = std::numeric_limits<float>::max();
constexpr std::uint32_t kLeaf = 4;
constexpr float kPi = std::numbers::pi_v<float>;

/** at's nearest point of the triangle (Ericson, Real-Time Collision
 * Detection, 5.1.5). */
vec3 nearestOn(const Triangle& triangle, vec3 at) {
  const auto [a, b, c] = triangle;
  const vec3 ab = b - a;
  const vec3 ac = c - a;
  const float d1 = dot(ab, at - a);
  const float d2 = dot(ac, at - a);
  if (d1 <= 0 && d2 <= 0) return a;
  const float d3 = dot(ab, at - b);
  const float d4 = dot(ac, at - b);
  if (d3 >= 0 && d4 <= d3) return b;
  const float vc = (d1 * d4) - (d3 * d2);
  if (vc <= 0 && d1 >= 0 && d3 <= 0) return a + (ab * (d1 / (d1 - d3)));
  const float d5 = dot(ab, at - c);
  const float d6 = dot(ac, at - c);
  if (d6 >= 0 && d5 <= d6) return c;
  const float vb = (d5 * d2) - (d1 * d6);
  if (vb <= 0 && d2 >= 0 && d6 <= 0) return a + (ac * (d2 / (d2 - d6)));
  const float va = (d3 * d6) - (d5 * d4);
  if (va <= 0 && d4 >= d3 && d5 >= d6) {
    return b + ((c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6))));
  }
  const float whole = va + vb + vc;
  return whole == 0 ? a : a + (ab * (vb / whole)) + (ac * (vc / whole));
}

float toBox(vec3 at, vec3 low, vec3 high) {
  float sum = 0;
  for (std::size_t axis = 0; axis < 3; ++axis) {
    const float past =
        std::max({low[axis] - at[axis], at[axis] - high[axis], 0.0F});
    sum += past * past;
  }
  return std::sqrt(sum);
}

/** Where the ray enters the box; kFar if it misses it. over: 1 / way. */
float enters(vec3 from, vec3 over, vec3 low, vec3 high) {
  float in = 0;
  float out = kFar;
  for (std::size_t axis = 0; axis < 3; ++axis) {
    const float one = (low[axis] - from[axis]) * over[axis];
    const float other = (high[axis] - from[axis]) * over[axis];
    in = std::max(in, std::min(one, other));
    out = std::min(out, std::max(one, other));
  }
  return in <= out ? in : kFar;
}

}  // namespace

/** count ways all over the sphere, evenly (Fibonacci's spiral). */
std::vector<vec3> waysAround(int count) {
  const float golden = kPi * (3 - std::sqrt(5.0F));
  std::vector<vec3> ways;
  for (int i = 0; i < count; ++i) {
    const float y =
        1 - (2 * (static_cast<float>(i) + 0.5F) / static_cast<float>(count));
    const float flat = std::sqrt(1 - (y * y));
    const float turn = golden * static_cast<float>(i);
    ways.push_back({flat * std::cos(turn), y, flat * std::sin(turn)});
  }
  return ways;
}

Tree::Tree(std::vector<Triangle> triangles) : triangles_(std::move(triangles)) {
  split(0, static_cast<std::uint32_t>(triangles_.size()));
}

void Tree::split(std::uint32_t start, std::uint32_t count) {
  const std::span mine = std::span(triangles_).subspan(start, count);
  const auto middle = [](const Triangle& t) { return t[0] + t[1] + t[2]; };
  Node node{.low = {kFar, kFar, kFar}, .high = {-kFar, -kFar, -kFar}};
  vec3 low = node.low;
  vec3 high = node.high;
  for (const Triangle& triangle : mine) {
    for (std::size_t axis = 0; axis < 3; ++axis) {
      for (const vec3& corner : triangle) {
        node.low[axis] = std::min(node.low[axis], corner[axis]);
        node.high[axis] = std::max(node.high[axis], corner[axis]);
      }
      low[axis] = std::min(low[axis], middle(triangle)[axis]);
      high[axis] = std::max(high[axis], middle(triangle)[axis]);
    }
  }
  node.start = start;
  node.count = count;
  const std::size_t here = nodes_.size();
  nodes_.push_back(node);
  if (count <= kLeaf) return;
  // Halves, across the longest side.
  const vec3 wide = high - low;
  std::size_t axis = wide.y > wide.x ? 1 : 0;
  if (wide.z > wide[axis]) axis = 2;
  const std::uint32_t half = count / 2;
  std::ranges::nth_element(mine, mine.begin() + half, {},
                           [&](const Triangle& t) { return middle(t)[axis]; });
  split(start, half);
  nodes_[here].start = static_cast<std::uint32_t>(nodes_.size());
  nodes_[here].count = 0;
  split(start + half, count - half);
}

float Tree::distance(vec3 at) const {
  float best = kFar;
  std::array<std::uint32_t, 64> waiting{};
  std::size_t size = 1;
  while (size > 0) {
    const std::uint32_t here = waiting.at(--size);
    const Node& node = nodes_[here];
    if (toBox(at, node.low, node.high) >= best) continue;
    for (std::uint32_t i = 0; i < node.count; ++i) {
      best = std::min(best,
                      length(at - nearestOn(triangles_[node.start + i], at)));
    }
    if (node.count > 0) continue;
    // The nearer child first: most of the other is then too far.
    std::array children{here + 1, node.start};
    const auto away = [&](std::uint32_t child) {
      return toBox(at, nodes_[child].low, nodes_[child].high);
    };
    if (away(children[0]) < away(children[1]))
      std::swap(children[0], children[1]);
    for (const std::uint32_t child : children) waiting.at(size++) = child;
  }
  return best;
}

TreeHit Tree::first(vec3 from, vec3 way, float most) const {
  const auto over = [](float x) { return 1 / (x == 0 ? 1e-20F : x); };
  const vec3 inverse{over(way.x), over(way.y), over(way.z)};
  TreeHit best;
  float far = most;
  std::array<std::uint32_t, 64> waiting{};
  std::size_t size = 1;
  while (size > 0) {
    const std::uint32_t here = waiting.at(--size);
    const Node& node = nodes_[here];
    if (enters(from, inverse, node.low, node.high) >= far) continue;
    if (node.count == 0) {
      waiting.at(size++) = node.start;
      waiting.at(size++) = here + 1;
      continue;
    }
    for (std::uint32_t i = 0; i < node.count; ++i) {
      // Möller and Trumbore's.
      const auto& [a, b, c] = triangles_[node.start + i];
      const vec3 ab = b - a;
      const vec3 ac = c - a;
      const vec3 p = cross(way, ac);
      const float facing = dot(ab, p);
      if (std::abs(facing) < 1e-12F) continue;
      const vec3 s = (from - a) / facing;
      const float u = dot(s, p);
      const vec3 q = cross(s, ab);
      const float v = dot(way, q);
      const float t = dot(ac, q);
      if (u < 0 || v < 0 || u + v > 1 || t <= 0 || t >= far) continue;
      far = t;
      best = Hit{.far = t, .back = facing < 0};
    }
  }
  return best;
}

Solid::Grid distancesOf(const Tree& tree, vec3 half, const Fineness& fineness) {
  const auto [cell, margin, furthest, looks] = fineness;
  Solid::Grid grid{.size = {}, .first = {}, .cell = cell, .away = {}};
  for (std::size_t axis = 0; axis < 3; ++axis) {
    const float steps = std::ceil(2 * (half[axis] + margin) / cell);
    grid.size.at(axis) = static_cast<std::uint32_t>(steps) + 1;
    grid.first[axis] = -steps * cell / 2;
  }
  const std::size_t row = grid.size[0];
  const std::size_t layer = row * grid.size[1];
  grid.away.resize(layer * grid.size[2]);
  // Inside, most ways out meet a triangle from its back; the odd hole in the
  // mesh changes little.
  const std::vector<vec3> ways = waysAround(looks);
  async::onAllCores("solid", grid.away.size(), [&](std::size_t i) {
    const vec3 at =
        grid.first + (cell * vec3{static_cast<float>(i % row),
                                  static_cast<float>(i % layer / row),
                                  static_cast<float>(i / layer)});
    const float away = std::min(tree.distance(at), furthest);
    const auto backs = std::ranges::count_if(ways, [&](const vec3& way) {
      const auto hit = tree.first(at, way, kFar);
      return hit && hit->back;
    });
    const bool inside = static_cast<std::size_t>(backs) * 5 > ways.size() * 3;
    grid.away[i] = inside ? -away : away;
  });
  return grid;
}

}  // namespace owl::model

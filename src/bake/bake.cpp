// SPDX-License-Identifier: BSD-3-Clause

#include "owl/bake/bake.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

#include "owl/async/all_cores.h"
#include "owl/bake/gltf.h"
#include "owl/bake/tree.h"
#include "owl/math/vec.h"
#include "owl/model/tree.h"

namespace owl::bake {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

/** A turn around an axis 1 long, by the right hand (Rodrigues' formula). */
class Turn {
 public:
  Turn(vec3 axis, float radians)
      : axis_(axis), sine_(std::sin(radians)), cosine_(std::cos(radians)) {}

  [[nodiscard]] vec3 of(vec3 way) const {
    return (way * cosine_) + (cross(axis_, way) * sine_) +
           (axis_ * (dot(axis_, way) * (1 - cosine_)));
  }

 private:
  vec3 axis_;
  float sine_;
  float cosine_;
};

}  // namespace

std::vector<Triangle> trianglesOf(const Mesh& mesh) {
  std::vector<Triangle> triangles;
  for (std::size_t i = 0; i + 2 < mesh.opaque.size(); i += 3) {
    triangles.push_back({mesh.corners[mesh.opaque[i]].at,
                         mesh.corners[mesh.opaque[i + 1]].at,
                         mesh.corners[mesh.opaque[i + 2]].at});
  }
  return triangles;
}

std::vector<float> occlusionOf(const Mesh& mesh, const Tree& tree, int side,
                               float reach) {
  constexpr float kNone = -1;
  constexpr int kRays = 96;
  const auto count =
      static_cast<std::size_t>(side) * static_cast<std::size_t>(side);

  // Where on the mesh each texel is.
  struct Spot {
    std::size_t texel;
    vec3 at;
    vec3 out; /**< The triangle's own, to leave it by. */
    vec3 normal;
  };
  std::vector<Spot> spots;
  std::vector<bool> taken(count);
  const auto texels = static_cast<float>(side);
  for (std::size_t i = 0; i + 2 < mesh.opaque.size(); i += 3) {
    const std::array corners{&mesh.corners[mesh.opaque[i]],
                             &mesh.corners[mesh.opaque[i + 1]],
                             &mesh.corners[mesh.opaque[i + 2]]};
    const vec2 a = corners[0]->uv * texels;
    const vec2 ab = (corners[1]->uv * texels) - a;
    const vec2 ac = (corners[2]->uv * texels) - a;
    const float area = cross(ab, ac);
    if (std::abs(area) < 1e-9F) continue;
    const vec3 out =
        math::normalOf({corners[0]->at, corners[1]->at, corners[2]->at});
    const auto from = [&](float p, float q, float r) {
      return std::max(0, static_cast<int>(std::floor(std::min({p, q, r}))));
    };
    const auto to = [&](float p, float q, float r) {
      return std::min(side - 1,
                      static_cast<int>(std::ceil(std::max({p, q, r}))));
    };
    const int x0 = from(a.x, a.x + ab.x, a.x + ac.x);
    const int x1 = to(a.x, a.x + ab.x, a.x + ac.x);
    const int y0 = from(a.y, a.y + ab.y, a.y + ac.y);
    const int y1 = to(a.y, a.y + ab.y, a.y + ac.y);
    for (int y = y0; y <= y1; ++y) {
      for (int x = x0; x <= x1; ++x) {
        const vec2 past =
            vec2{static_cast<float>(x) + 0.5F, static_cast<float>(y) + 0.5F} -
            a;
        const float v = cross(past, ac) / area;
        const float w = cross(ab, past) / area;
        const std::size_t texel =
            (static_cast<std::size_t>(y) * static_cast<std::size_t>(side)) +
            static_cast<std::size_t>(x);
        if (v < 0 || w < 0 || v + w > 1 || taken[texel]) continue;
        taken[texel] = true;
        const auto mix = [&](vec3 Corner::* what) {
          return (corners[0]->*what * (1 - v - w)) + (corners[1]->*what * v) +
                 (corners[2]->*what * w);
        };
        spots.push_back({.texel = texel,
                         .at = mix(&Corner::at),
                         .out = out,
                         .normal = normalized(mix(&Corner::normal))});
      }
    }
  }

  // A matte wall's share of each way is its cosine: a sphere resting on it.
  const std::vector<vec3> sphere = model::waysAround(kRays);
  std::vector<float> open(count, kNone);
  async::onAllCores("bake", spots.size(), [&](std::size_t i) {
    const Spot& spot = spots[i];
    // Off the skin a little, or it would be in its own way.
    const vec3 from = spot.at + (spot.out * reach * 0.003F);
    // Turned a little more for each texel: noise, and no bands.
    const Turn turn(spot.normal,
                    static_cast<float>((spot.texel * 137) % 360) * kPi / 180);
    float light = 0;
    int rays = 0;
    for (const vec3& way : sphere) {
      const vec3 to = normalized(spot.normal + turn.of(way));
      if (dot(to, spot.out) <= 0) continue;
      ++rays;
      const auto hit = tree.first(from, to, reach);
      // What is further sends more light of its own.
      light += hit ? hit->far / reach : 1;
    }
    open[spot.texel] = rays > 0 ? light / static_cast<float>(rays) : 1;
  });

  // Out over the gaps between the pieces, a texel at a time.
  for (int step = 0; step < 16; ++step) {
    const std::vector<float> before = open;
    async::onAllCores("bake", static_cast<std::size_t>(side),
                      [&](std::size_t row) {
                        const int y = static_cast<int>(row);
                        for (int x = 0; x < side; ++x) {
                          const auto at = [&](int i, int j) {
                            return (static_cast<std::size_t>(j) *
                                    static_cast<std::size_t>(side)) +
                                   static_cast<std::size_t>(i);
                          };
                          if (before[at(x, y)] != kNone) continue;
                          float sum = 0;
                          int found = 0;
                          for (int j = std::max(y - 1, 0);
                               j <= std::min(y + 1, side - 1); ++j) {
                            for (int i = std::max(x - 1, 0);
                                 i <= std::min(x + 1, side - 1); ++i) {
                              if (before[at(i, j)] == kNone) continue;
                              sum += before[at(i, j)];
                              ++found;
                            }
                          }
                          if (found > 0)
                            open[at(x, y)] = sum / static_cast<float>(found);
                        }
                      });
  }
  std::ranges::replace(open, kNone, 1.0F);
  return open;
}

std::vector<float> occlusionOf(const Relief& relief) {
  const auto side = static_cast<std::size_t>(relief.side);
  constexpr int kWays = 16;
  // As far as a sixteenth of the picture, each step half as long again.
  std::vector<int> steps;
  for (float far = 1; far < static_cast<float>(relief.side) / 16; far *= 1.5F) {
    steps.push_back(static_cast<int>(std::lround(far)));
  }
  const float tall =
      relief.deep * static_cast<float>(relief.side);  // In texels.
  std::vector<float> open(side * side);
  async::onAllCores("bake", side, [&](std::size_t row) {
    for (std::size_t x = 0; x < side; ++x) {
      const float here = relief.heights[(row * side) + x];
      float light = 0;
      for (int way = 0; way < kWays; ++way) {
        const float turn = 2 * kPi * static_cast<float>(way) / kWays;
        // The horizon that way: a matte wall loses the square of its sine.
        float steepest = 0;
        for (const int step : steps) {
          const auto at = [&](std::size_t from, float by) {
            const auto moved = static_cast<std::ptrdiff_t>(from) +
                               std::lround(by * static_cast<float>(step));
            const auto whole = static_cast<std::ptrdiff_t>(side);
            return static_cast<std::size_t>(((moved % whole) + whole) % whole);
          };
          const float there = relief.heights[(at(row, std::sin(turn)) * side) +
                                             at(x, std::cos(turn))];
          steepest = std::max(steepest,
                              (there - here) * tall / static_cast<float>(step));
        }
        light += 1 / (1 + (steepest * steepest));
      }
      open[(row * side) + x] = light / kWays;
    }
  });
  return open;
}

}  // namespace owl::bake

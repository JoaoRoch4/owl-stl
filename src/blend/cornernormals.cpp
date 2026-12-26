// SPDX-License-Identifier: BSD-3-Clause

#include "cornernormals.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <ranges>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

#include "owl/math/vec.h"

namespace owl::blend::detail {

namespace {

using math::vec3;

constexpr int kNone = -1;

/** The angle between two ways 1 long. */
float angleOf(vec3 a, vec3 b) {
  return std::acos(std::clamp(dot(a, b), -1.0F, 1.0F));
}

/** A face's side, from one of its corners to the next. */
struct Side {
  int low = 0; /**< The two points it joins, in order. */
  int high = 0;
  int corner = 0;
  int next = 0;
  int face = 0;
  bool up = false; /**< It goes from low to high. */
};

/** Around each point, the corners that share a normal. */
class Fans {
 public:
  Fans(const Shape& shape, std::span<const vec3> faces,
       std::optional<float> angle)
      : shape_(shape),
        faces_(faces),
        before_(shape.corners.size()),
        after_(shape.corners.size()),
        ahead_(shape.corners.size(), kNone),
        behind_(shape.corners.size(), kNone) {
    std::vector<Side> sides;
    sides.reserve(shape.corners.size());
    for (std::size_t face = 0; face < faces.size(); ++face) {
      const int first = shape.starts[face];
      const int end = shape.starts[face + 1];
      for (int corner = first; corner < end; ++corner) {
        const int next = corner + 1 == end ? first : corner + 1;
        after_[at(corner)] = next;
        before_[at(next)] = corner;
        const int from = pointOf(corner);
        const int to = pointOf(next);
        sides.push_back({.low = std::min(from, to),
                         .high = std::max(from, to),
                         .corner = corner,
                         .next = next,
                         .face = static_cast<int>(face),
                         .up = from < to});
      }
    }
    join(sides, angle);
  }

  /** fan(corners) for each: its corners, in order around the point. */
  template <typename Use>
  void each(const Use& use) const {
    std::vector<bool> met(shape_.corners.size());
    std::vector<int> fan;
    for (std::size_t corner = 0; corner < met.size(); ++corner) {
      if (met[corner]) continue;
      // Back to where it starts, or around to this one, its first.
      int start = static_cast<int>(corner);
      while (behind_[at(start)] != kNone &&
             behind_[at(start)] != static_cast<int>(corner)) {
        start = behind_[at(start)];
      }
      if (behind_[at(start)] != kNone) start = static_cast<int>(corner);
      fan.clear();
      for (int one = start; one != kNone && !met[at(one)];
           one = ahead_[at(one)]) {
        met[at(one)] = true;
        fan.push_back(one);
      }
      use(std::span<const int>(fan));
    }
  }

  /** The way from a corner to the one before it, or after it, in its face. */
  [[nodiscard]] vec3 toBefore(int corner) const {
    return toward(corner, before_[at(corner)]);
  }
  [[nodiscard]] vec3 toAfter(int corner) const {
    return toward(corner, after_[at(corner)]);
  }

 private:
  static std::size_t at(int index) { return static_cast<std::size_t>(index); }
  [[nodiscard]] int pointOf(int corner) const {
    return shape_.corners[at(corner)];
  }
  [[nodiscard]] vec3 toward(int corner, int other) const {
    return normalized(shape_.points[at(pointOf(other))] -
                      shape_.points[at(pointOf(corner))]);
  }

  /** Joins the corners on both sides of each edge that isn't a sharp one. */
  void join(std::vector<Side>& sides, std::optional<float> angle) {
    std::ranges::sort(sides, {}, [](const Side& side) {
      return std::tuple(side.low, side.high);
    });
    std::vector<std::pair<int, int>> sharp;
    for (std::size_t edge = 0; edge < shape_.sharp.size(); ++edge) {
      if (!shape_.sharp[edge]) continue;
      const auto [a, b] = shape_.edges[edge];
      sharp.emplace_back(std::min(a, b), std::max(a, b));
    }
    std::ranges::sort(sharp);
    const auto flat = [&](int face) {
      return !shape_.flat.empty() && shape_.flat[at(face)];
    };
    const float least = angle ? std::cos(*angle) : -2.0F;
    for (std::size_t first = 0; first < sides.size();) {
      const Side& one = sides[first];
      std::size_t end = first + 1;
      while (end < sides.size() && sides[end].low == one.low &&
             sides[end].high == one.high) {
        ++end;
      }
      const bool pair = end - first == 2;
      first = end;
      // Of a single face, of three, or of two that face opposite ways: sharp.
      if (!pair) continue;
      const Side& other = sides[end - 1];
      if (one.up == other.up || flat(one.face) || flat(other.face) ||
          dot(faces_[at(one.face)], faces_[at(other.face)]) < least ||
          std::ranges::binary_search(sharp, std::pair(one.low, one.high))) {
        continue;
      }
      ahead_[at(one.corner)] = other.next;
      behind_[at(other.next)] = one.corner;
      ahead_[at(other.corner)] = one.next;
      behind_[at(one.next)] = other.corner;
    }
  }

  const Shape& shape_;
  std::span<const vec3> faces_;
  std::vector<int> before_; /**< Each corner's neighbors in its face. */
  std::vector<int> after_;
  std::vector<int> ahead_; /**< The corner across the side that starts in it. */
  std::vector<int> behind_; /**< And across the one that ends in it. */
};

/**
 * How a .blend keeps a normal someone turned: two parts of a whole, of 32767.
 * The first is how far it leans from the fan's own, of the fan's opening (the
 * mean angle of its edges from the normal), or, negative, of the rest of a
 * turn. The second is which way it leans, around the normal: of the angle from
 * the fan's first edge to its last, or, negative, of the rest of a turn.
 */
class Leaning {
 public:
  Leaning(vec3 normal, std::span<const vec3> edges) : normal_(normal) {
    const vec3 first = edges.front();
    const vec3 last = edges.back();
    constexpr float kAlong = 1 - 1e-4F;
    if (std::abs(dot(first, normal)) >= kAlong ||
        std::abs(dot(last, normal)) >= kAlong) {
      return;  // An edge along the normal gives no way to count from.
    }
    for (const vec3 edge : edges) opening_ += angleOf(edge, normal);
    opening_ /= static_cast<float>(edges.size());
    const auto level = [&](vec3 way) {
      return normalized(way - (normal * dot(way, normal)));
    };
    from_ = level(first);
    side_ = normalized(cross(normal, from_));
    const vec3 to = level(last);
    around_ = dot(from_, to) >= kAlong ? kTurn : angleOf(from_, to);
    if (around_ != kTurn && dot(side_, to) < 0) around_ = kTurn - around_;
  }

  [[nodiscard]] vec3 of(std::array<std::int16_t, 2> kept) const {
    if (kept[0] == 0 || opening_ == 0 || around_ == 0) return normal_;
    const auto part = [](std::int16_t code, float whole) {
      const float share = static_cast<float>(code) / 32767;
      return share * (share > 0 ? whole : kTurn - whole);
    };
    const float lean = part(kept[0], opening_);
    const float turn = part(kept[1], around_);
    return (normal_ * std::cos(lean)) +
           (((from_ * std::cos(turn)) + (side_ * std::sin(turn))) *
            std::sin(lean));
  }

 private:
  static constexpr float kTurn = 2 * std::numbers::pi_v<float>;
  vec3 normal_;
  vec3 from_;
  vec3 side_;
  float opening_ = 0;
  float around_ = 0;
};

}  // namespace

std::vector<vec3> faceNormals(const Shape& shape) {
  std::vector<vec3> made;
  made.reserve(shape.starts.size() - 1);
  for (std::size_t face = 0; face + 1 < shape.starts.size(); ++face) {
    const auto corners = shape.corners.subspan(
        static_cast<std::size_t>(shape.starts[face]),
        static_cast<std::size_t>(shape.starts[face + 1] - shape.starts[face]));
    // Newell's: right for a face that isn't quite flat, too.
    vec3 normal;
    if (!corners.empty()) {
      const vec3 origin =
          shape.points[static_cast<std::size_t>(corners.front())];
      vec3 last =
          shape.points[static_cast<std::size_t>(corners.back())] - origin;
      for (const int corner : corners) {
        const vec3 next =
            shape.points[static_cast<std::size_t>(corner)] - origin;
        normal = normal + cross(last, next);
        last = next;
      }
    }
    normal = normalized(normal);
    made.push_back(normal == vec3{} ? vec3{0, 0, 1} : normal);
  }
  return made;
}

std::vector<vec3> cornerNormals(
    const Shape& shape, std::span<const vec3> faces, std::optional<float> angle,
    std::span<const std::array<std::int16_t, 2>> turned) {
  std::vector<int> face_of(shape.corners.size());
  for (std::size_t face = 0; face < faces.size(); ++face) {
    std::fill(face_of.begin() + shape.starts[face],
              face_of.begin() + shape.starts[face + 1], static_cast<int>(face));
  }
  std::vector<vec3> made(shape.corners.size());
  const Fans fans(shape, faces, angle);
  std::vector<vec3> edges;
  fans.each([&](std::span<const int> fan) {
    vec3 sum;
    for (const int corner : fan) {
      const vec3 face = faces[static_cast<std::size_t>(
          face_of[static_cast<std::size_t>(corner)])];
      sum = sum + (face * angleOf(fans.toBefore(corner), fans.toAfter(corner)));
    }
    vec3 normal = normalized(sum);
    if (normal == vec3{}) {
      normal = faces[static_cast<std::size_t>(
          face_of[static_cast<std::size_t>(fan.front())])];
    }
    if (turned.empty()) {
      for (const int corner : fan) {
        made[static_cast<std::size_t>(corner)] = normal;
      }
      return;
    }
    // The fan's edges the way Blender goes around it, which is the other.
    edges.clear();
    for (const int corner : fan | std::views::reverse) {
      edges.push_back(fans.toAfter(corner));
    }
    edges.push_back(fans.toBefore(fan.front()));
    const Leaning leaning(normal, edges);
    for (const int corner : fan) {
      const auto at = static_cast<std::size_t>(corner);
      made[at] = leaning.of(turned[at]);
    }
  });
  return made;
}

}  // namespace owl::blend::detail

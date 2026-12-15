// SPDX-License-Identifier: BSD-3-Clause
// owl::image: the frames of an animated picture (GIF, WebP, AVIF), one at a
// time.

#ifndef OWL_IMAGE_ANIMATION_H
#define OWL_IMAGE_ANIMATION_H

#include <chrono>
#include <cstddef>
#include <expected>
#include <memory>
#include <span>

#include "owl/image/image.h"

namespace owl::image {

/** One frame, whole (what the earlier frames left under it included). */
struct Frame {
  Pixels pixels; /**< The frame, RGBA8 premultiplied, the animation's size. */
  std::chrono::milliseconds duration{}; /**< How long it shows. */
};

/**
 * An animated picture, its frames decoded one by one. The bytes it was
 * opened from belong to the caller and must outlive it. Not thread-safe: one
 * thread at a time.
 */
class Animation {
 public:
  virtual ~Animation() = default;
  Animation(const Animation&) = delete;
  Animation& operator=(const Animation&) = delete;

  /** The canvas every frame fills. */
  [[nodiscard]] Size size() const { return size_; }
  /** How many frames there are. */
  [[nodiscard]] int frameCount() const { return frames_; }
  /** How many times it plays; 0 is forever. */
  [[nodiscard]] int loops() const { return loops_; }
  /** The next frame: after the last, the first again. */
  [[nodiscard]] virtual std::expected<Frame, Error> next() = 0;
  /** Makes the first frame the next one. */
  virtual void rewind() = 0;

 protected:
  Animation() = default;

  Size size_;
  int frames_ = 0;
  int loops_ = 0;
};

/**
 * The frames of file: GIF, WebP or AVIF with more than one frame. A still
 * picture, a one-frame GIF included, is kUnsupported: open() reads it.
 */
[[nodiscard]] std::expected<std::unique_ptr<Animation>, Error> openAnimation(
    std::span<const std::byte> file);

/** Whether file has more than one frame, without decoding its pixels. */
[[nodiscard]] bool animated(std::span<const std::byte> file);

/**
 * How long a frame of delay shows: a delay under 20 ms (0 included) is
 * 100 ms, as browsers do.
 */
[[nodiscard]] constexpr std::chrono::milliseconds shownFor(
    std::chrono::milliseconds delay) {
  return delay < std::chrono::milliseconds(20) ? std::chrono::milliseconds(100)
                                               : delay;
}

}  // namespace owl::image

#endif  // OWL_IMAGE_ANIMATION_H

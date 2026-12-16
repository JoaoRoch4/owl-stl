// SPDX-License-Identifier: BSD-3-Clause
// owl::image: AVIF on libavif with dav1d (SIMD in its assembly). AV1 has no
// region decode: read() decodes the whole frame and cuts the region out.
#include <avif/avif.h>

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

#include "chandle.h"
#include "formats.h"
#include "owl/image/animation.h"
#include "owl/image/decoder.h"
#include "owl/image/image.h"
#include "owl/image/orientation.h"

namespace owl::image {
namespace {

using AvifHandle = CHandle<avifDecoder, avifDecoderDestroy>;

Error failure(avifResult result) {
  const ErrorKind kind = result == AVIF_RESULT_NOT_IMPLEMENTED
                             ? ErrorKind::kUnsupported
                             : ErrorKind::kCorrupt;
  return {kind, std::string("libavif: ") + avifResultToString(result)};
}

// HEIF turns by irot (anticlockwise quarter turns) and then mirrors by imir
// (axis 0 swaps top and bottom, axis 1 left and right): the same as one EXIF
// orientation. Indexed [mirror: none, axis 0, axis 1][angle].
constexpr Orientation kHeifTurns[3][4] = {
    {Orientation::kNormal, Orientation::kRotate270, Orientation::kRotate180,
     Orientation::kRotate90},
    {Orientation::kFlip, Orientation::kTranspose, Orientation::kMirror,
     Orientation::kTransverse},
    {Orientation::kMirror, Orientation::kTransverse, Orientation::kFlip,
     Orientation::kTranspose},
};

Orientation heifOrientation(const avifImage& image) {
  const int angle = (image.transformFlags & AVIF_TRANSFORM_IROT) != 0
                        ? image.irot.angle % 4
                        : 0;
  const int mirror = (image.transformFlags & AVIF_TRANSFORM_IMIR) != 0
                         ? 1 + (image.imir.axis & 1)
                         : 0;
  return kHeifTurns[mirror][angle];
}

// A decoder over file, parsed (its first image's size and properties known).
std::expected<AvifHandle, Error> parse(std::span<const std::byte> file) {
  AvifHandle decoder(avifDecoderCreate());
  if (!decoder) {
    return std::unexpected(Error{ErrorKind::kCorrupt, "libavif: no memory"});
  }
  decoder->maxThreads =
      static_cast<int>(std::max(1u, std::thread::hardware_concurrency()));
  avifResult result = avifDecoderSetIOMemory(
      decoder.get(), std::bit_cast<const std::uint8_t*>(file.data()),
      file.size());
  if (result == AVIF_RESULT_OK) result = avifDecoderParse(decoder.get());
  if (result != AVIF_RESULT_OK) return std::unexpected(failure(result));
  return decoder;
}

// The decoder's current image as RGBA8, premultiplied.
std::expected<Pixels, Error> toRgba(const avifDecoder& decoder, Size size) {
  Pixels frame = Pixels::make(size);
  avifRGBImage rgb{};
  avifRGBImageSetDefaults(&rgb, decoder.image);
  rgb.format = AVIF_RGB_FORMAT_RGBA;
  rgb.depth = 8;
  rgb.alphaPremultiplied = AVIF_TRUE;
  rgb.maxThreads = decoder.maxThreads;
  rgb.pixels = std::bit_cast<std::uint8_t*>(frame.data.get());
  rgb.rowBytes = static_cast<std::uint32_t>(frame.stride);
  const avifResult converted = avifImageYUVToRGB(decoder.image, &rgb);
  if (converted != AVIF_RESULT_OK) return std::unexpected(failure(converted));
  return frame;
}

class AvifDecoder final : public Decoder {
 public:
  AvifDecoder(std::span<const std::byte> file, const avifImage& image)
      : file_(file) {
    size_ = {static_cast<int>(image.width), static_cast<int>(image.height)};
    orientation_ = heifOrientation(image);
  }

  bool regions() const override { return false; }
  std::string_view format() const override { return "avif"; }

  std::expected<Pixels, Error> read(Rect region, Size out) override {
    const Rect cut = clip(region, size_);
    if (cut.empty() || out.empty()) return std::unexpected(emptyRead());
    auto decoder = parse(file_);
    if (!decoder) return std::unexpected(decoder.error());
    const avifResult next = avifDecoderNextImage(decoder->get());
    if (next != AVIF_RESULT_OK) return std::unexpected(failure(next));

    // The whole frame, rows packed (width × 4 bytes).
    noteBytes(static_cast<std::size_t>(size_.width) * 4 *
              static_cast<std::size_t>(size_.height));
    auto frame = toRgba(**decoder, size_);
    if (!frame) return std::unexpected(frame.error());
    return cutOut(*frame, cut, out);
  }

 private:
  std::span<const std::byte> file_;
};

// An AVIF image sequence, frame by frame: avifDecoderNthImage() decodes from
// the keyframe before the frame asked for, so next() in order is cheap.
class AvifAnimation final : public Animation {
 public:
  explicit AvifAnimation(AvifHandle decoder) : decoder_(std::move(decoder)) {
    size_ = {static_cast<int>(decoder_->image->width),
             static_cast<int>(decoder_->image->height)};
    frames_ = decoder_->imageCount;
    // repetitionCount: how many times it repeats after the first play, or
    // AVIF_REPETITION_COUNT_INFINITE (-1) / _UNKNOWN (-2), both forever.
    loops_ = decoder_->repetitionCount >= 0 ? decoder_->repetitionCount + 1
                                            : 0;
  }

  std::expected<Frame, Error> next() override {
    if (index_ >= frames_) index_ = 0;
    const avifResult result =
        avifDecoderNthImage(decoder_.get(), static_cast<std::uint32_t>(index_));
    if (result != AVIF_RESULT_OK) return std::unexpected(failure(result));
    auto pixels = toRgba(*decoder_, size_);
    if (!pixels) return std::unexpected(pixels.error());
    ++index_;
    const std::chrono::milliseconds delay(static_cast<std::int64_t>(
        std::lround(decoder_->imageTiming.duration * 1000.0)));
    return Frame{std::move(*pixels), shownFor(delay)};
  }

  void rewind() override { index_ = 0; }

 private:
  AvifHandle decoder_;
  int index_ = 0;
};

}  // namespace

bool avifAnimated(std::span<const std::byte> file) {
  auto decoder = parse(file);
  return decoder && (*decoder)->imageCount > 1;
}

std::expected<std::unique_ptr<Animation>, Error> openAvifAnimation(
    std::span<const std::byte> file) {
  auto decoder = parse(file);
  if (!decoder) return std::unexpected(decoder.error());
  return std::make_unique<AvifAnimation>(std::move(*decoder));
}

bool isAvif(std::span<const std::byte> file) {
  // An ISO BMFF file starts with its ftyp box: its size, "ftyp", the major
  // brand, a minor version and the compatible brands.
  if (!startsWith(file, "ftyp", 4)) return false;
  const std::size_t box = std::min<std::size_t>(
      file.size(), std::to_integer<std::size_t>(file[0]) << 24 |
                       std::to_integer<std::size_t>(file[1]) << 16 |
                       std::to_integer<std::size_t>(file[2]) << 8 |
                       std::to_integer<std::size_t>(file[3]));
  for (std::size_t at = 8; at + 4 <= box; at += at == 8 ? 8 : 4) {
    if (startsWith(file, "avif", at) || startsWith(file, "avis", at)) {
      return true;
    }
  }
  return false;
}

std::expected<std::unique_ptr<Decoder>, Error> openAvif(
    std::span<const std::byte> file) {
  auto decoder = parse(file);
  if (!decoder) return std::unexpected(decoder.error());
  return std::make_unique<AvifDecoder>(file, *(*decoder)->image);
}

}  // namespace owl::image

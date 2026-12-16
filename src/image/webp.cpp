// SPDX-License-Identifier: BSD-3-Clause
// owl::image: WebP on libwebp (SIMD), which crops and scales while it
// decodes (WebPDecoderConfig's use_cropping and use_scaling), into
// premultiplied RGBA (MODE_rgbA) written straight into the Pixels.
#include <webp/decode.h>
#include <webp/demux.h>

#include <algorithm>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "chandle.h"
#include "formats.h"
#include "owl/image/animation.h"
#include "owl/image/decoder.h"
#include "owl/image/image.h"
#include "owl/image/orientation.h"
#include "owl/image/scale.h"

namespace owl::image {
namespace {

using Demuxer = CHandle<WebPDemuxer, WebPDemuxDelete>;

// A decoder config, owned: WebPFreeDecBuffer() on the way out, whatever the
// output was (the user, 2026-12-15: "Nas bibliotecas em C, faz um wrapper
// raii").
class Config {
 public:
  Config() { ok_ = WebPInitDecoderConfig(&config_) != 0; }
  ~Config() { WebPFreeDecBuffer(&config_.output); }
  Config(const Config&) = delete;
  Config& operator=(const Config&) = delete;

  [[nodiscard]] bool ok() const { return ok_; }
  WebPDecoderConfig* operator->() { return &config_; }
  WebPDecoderConfig* get() { return &config_; }

 private:
  WebPDecoderConfig config_{};
  bool ok_ = false;
};

Error failure(VP8StatusCode status) {
  if (status == VP8_STATUS_UNSUPPORTED_FEATURE) {
    return {ErrorKind::kUnsupported, "libwebp: unsupported feature"};
  }
  return {ErrorKind::kCorrupt,
          "libwebp: status " + std::to_string(static_cast<int>(status))};
}

// The EXIF orientation in the file's EXIF chunk, if it has one.
Orientation readOrientation(std::span<const std::byte> file) {
  const WebPData data{std::bit_cast<const std::uint8_t*>(file.data()),
                      file.size()};
  const Demuxer demux(WebPDemux(&data));
  if (!demux ||
      (WebPDemuxGetI(demux.get(), WEBP_FF_FORMAT_FLAGS) & EXIF_FLAG) == 0) {
    return Orientation::kNormal;
  }
  WebPChunkIterator chunk{};
  if (WebPDemuxGetChunk(demux.get(), "EXIF", 1, &chunk) == 0) {
    return Orientation::kNormal;
  }
  std::span<const std::uint8_t> tiff(chunk.chunk.bytes, chunk.chunk.size);
  constexpr std::uint8_t kExif[] = {'E', 'x', 'i', 'f', 0, 0};
  if (tiff.size() >= 6 && std::equal(kExif, kExif + 6, tiff.begin())) {
    tiff = tiff.subspan(6);
  }
  const Orientation orientation = exifOrientation(std::as_bytes(tiff));
  WebPDemuxReleaseChunkIterator(&chunk);
  return orientation;
}

class WebpDecoder final : public Decoder {
 public:
  WebpDecoder(std::span<const std::byte> file, Size size,
              Orientation orientation)
      : file_(file) {
    size_ = size;
    orientation_ = orientation;
  }

  bool regions() const override { return true; }
  std::string_view format() const override { return "webp"; }

  std::expected<Pixels, Error> read(Rect region, Size out) override {
    const int x0 = std::max(region.x, 0);
    const int y0 = std::max(region.y, 0);
    const int x1 = std::min(region.x + region.width, size_.width);
    const int y1 = std::min(region.y + region.height, size_.height);
    if (x1 <= x0 || y1 <= y0 || out.empty()) {
      return std::unexpected(
          Error{ErrorKind::kUnsupported, "empty region or output"});
    }
    // libwebp crops from even coordinates only.
    const int left = x0 & ~1;
    const int top = y0 & ~1;
    const bool direct = left == x0 && top == y0 && out.width <= x1 - x0 &&
                        out.height <= y1 - y0;
    // Straight: libwebp scales down into out. Otherwise (an odd corner, or
    // out larger than the region): the even crop as it is, then RowScaler.
    const Size decoded = direct ? out : Size{x1 - left, y1 - top};
    Pixels pixels = Pixels::make(decoded);
    noteBytes(pixels.stride * static_cast<std::size_t>(decoded.height));

    Config config;
    if (!config.ok()) {
      return std::unexpected(Error{ErrorKind::kUnsupported, "libwebp ABI"});
    }
    config->options.use_cropping = 1;
    config->options.crop_left = left;
    config->options.crop_top = top;
    config->options.crop_width = x1 - left;
    config->options.crop_height = y1 - top;
    if (direct && (out.width != x1 - x0 || out.height != y1 - y0)) {
      config->options.use_scaling = 1;
      config->options.scaled_width = out.width;
      config->options.scaled_height = out.height;
    }
    config->output.colorspace = MODE_rgbA;
    config->output.is_external_memory = 1;
    config->output.u.RGBA.rgba =
        std::bit_cast<std::uint8_t*>(pixels.data.get());
    config->output.u.RGBA.stride = static_cast<int>(pixels.stride);
    config->output.u.RGBA.size =
        pixels.stride * static_cast<std::size_t>(decoded.height);
    const VP8StatusCode status =
        WebPDecode(std::bit_cast<const std::uint8_t*>(file_.data()),
                   file_.size(), config.get());
    if (status != VP8_STATUS_OK) return std::unexpected(failure(status));
    if (direct) return pixels;

    RowScaler scaler({x1 - x0, y1 - y0}, out);
    noteBytes(pixels.stride * static_cast<std::size_t>(decoded.height) +
              scaler.bytes());
    for (int y = y0 - top; y < decoded.height; ++y) {
      scaler.push(pixels.row(y) + static_cast<std::size_t>(x0 - left) * 4);
    }
    return scaler.take();
  }

 private:
  std::span<const std::byte> file_;
};

using AnimDecoder = CHandle<WebPAnimDecoder, WebPAnimDecoderDelete>;

// An animated WebP's frames, each one already composed by libwebp over the
// ones before it, premultiplied (MODE_rgbA).
class WebpAnimation final : public Animation {
 public:
  WebpAnimation(AnimDecoder decoder, const WebPAnimInfo& info)
      : decoder_(std::move(decoder)) {
    size_ = {static_cast<int>(info.canvas_width),
             static_cast<int>(info.canvas_height)};
    frames_ = static_cast<int>(info.frame_count);
    loops_ = static_cast<int>(info.loop_count);
  }

  std::expected<Frame, Error> next() override {
    if (WebPAnimDecoderHasMoreFrames(decoder_.get()) == 0) rewind();
    std::uint8_t* canvas = nullptr;
    int ends_at = 0;  // When this frame ends, in ms from the start.
    if (WebPAnimDecoderGetNext(decoder_.get(), &canvas, &ends_at) == 0) {
      return std::unexpected(
          Error{ErrorKind::kCorrupt, "libwebp: a frame failed to decode"});
    }
    Pixels pixels = Pixels::make(size_);
    // libwebp's canvas: rows packed, width × 4 bytes each, like ours.
    std::memcpy(pixels.data.get(), canvas,
                pixels.stride * static_cast<std::size_t>(size_.height));
    const std::chrono::milliseconds delay(ends_at - started_at_);
    started_at_ = ends_at;
    return Frame{std::move(pixels), shownFor(delay)};
  }

  void rewind() override {
    WebPAnimDecoderReset(decoder_.get());
    started_at_ = 0;
  }

 private:
  AnimDecoder decoder_;
  int started_at_ = 0;
};

}  // namespace

bool webpAnimated(std::span<const std::byte> file) {
  const WebPData data{std::bit_cast<const std::uint8_t*>(file.data()),
                      file.size()};
  // The demuxer reads the chunks only: no pixel is decoded.
  const Demuxer demux(WebPDemux(&data));
  return demux && WebPDemuxGetI(demux.get(), WEBP_FF_FRAME_COUNT) > 1;
}

std::expected<std::unique_ptr<Animation>, Error> openWebpAnimation(
    std::span<const std::byte> file) {
  const WebPData data{std::bit_cast<const std::uint8_t*>(file.data()),
                      file.size()};
  WebPAnimDecoderOptions options{};
  if (WebPAnimDecoderOptionsInit(&options) == 0) {
    return std::unexpected(
        Error{ErrorKind::kUnsupported, "libwebp: version mismatch"});
  }
  options.color_mode = MODE_rgbA;
  options.use_threads = 1;
  AnimDecoder decoder(WebPAnimDecoderNew(&data, &options));
  WebPAnimInfo info{};
  if (!decoder || WebPAnimDecoderGetInfo(decoder.get(), &info) == 0) {
    return std::unexpected(
        Error{ErrorKind::kCorrupt, "libwebp: not an animation"});
  }
  return std::make_unique<WebpAnimation>(std::move(decoder), info);
}

bool isWebp(std::span<const std::byte> file) {
  constexpr unsigned char kRiff[] = {'R', 'I', 'F', 'F'};
  constexpr unsigned char kWebp[] = {'W', 'E', 'B', 'P'};
  const auto same = [](unsigned char a, std::byte b) {
    return std::byte{a} == b;
  };
  return file.size() >= 12 &&
         std::equal(kRiff, kRiff + 4, file.begin(), same) &&
         std::equal(kWebp, kWebp + 4, file.begin() + 8, same);
}

std::expected<std::unique_ptr<Decoder>, Error> openWebp(
    std::span<const std::byte> file) {
  WebPBitstreamFeatures features{};
  const VP8StatusCode status = WebPGetFeatures(
      std::bit_cast<const std::uint8_t*>(file.data()), file.size(), &features);
  if (status != VP8_STATUS_OK) return std::unexpected(failure(status));
  if (features.has_animation != 0) {
    // Animations are openAnimation()'s.
    return std::unexpected(Error{ErrorKind::kUnsupported, "an animated WebP"});
  }
  return std::make_unique<WebpDecoder>(
      file, Size{features.width, features.height}, readOrientation(file));
}

}  // namespace owl::image

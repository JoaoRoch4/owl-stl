// SPDX-License-Identifier: BSD-3-Clause
// owl::image: JPEG XL on libjxl (SIMD through highway), on its own threads.
// libjxl gives whole frames: read() decodes the frame and cuts the region
// out. An animation shows its first frame here.
#include <jxl/decode.h>
#include <jxl/resizable_parallel_runner.h>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "chandle.h"
#include "formats.h"
#include "owl/image/decoder.h"
#include "owl/image/image.h"
#include "owl/image/orientation.h"

namespace owl::image {
namespace {

using JxlHandle = CHandle<JxlDecoder, JxlDecoderDestroy>;
using RunnerHandle = CHandle<void, JxlResizableParallelRunnerDestroy>;

Error corrupt(std::string_view what) {
  return {ErrorKind::kCorrupt, "libjxl: " + std::string(what)};
}

// Runs libjxl over file: always the basic info; with frame, the first frame
// too, as RGBA8 in the stored orientation.
std::expected<JxlBasicInfo, Error> decode(std::span<const std::byte> file,
                                          Pixels* frame) {
  const JxlHandle decoder(JxlDecoderCreate(nullptr));
  if (!decoder) return std::unexpected(corrupt("no memory"));
  JxlDecoder* dec = decoder.get();
  RunnerHandle runner;
  int events = JXL_DEC_BASIC_INFO;
  if (frame != nullptr) {
    events |= JXL_DEC_FULL_IMAGE;
    runner.reset(JxlResizableParallelRunnerCreate(nullptr));
    if (runner &&
        JxlDecoderSetParallelRunner(dec, JxlResizableParallelRunner,
                                    runner.get()) != JXL_DEC_SUCCESS) {
      return std::unexpected(corrupt("no threads"));
    }
  }
  if (JxlDecoderSubscribeEvents(dec, events) != JXL_DEC_SUCCESS ||
      JxlDecoderSetKeepOrientation(dec, JXL_TRUE) != JXL_DEC_SUCCESS ||
      JxlDecoderSetInput(dec, std::bit_cast<const std::uint8_t*>(file.data()),
                         file.size()) != JXL_DEC_SUCCESS) {
    return std::unexpected(corrupt("setup"));
  }
  JxlDecoderCloseInput(dec);
  const JxlPixelFormat format{4, JXL_TYPE_UINT8, JXL_NATIVE_ENDIAN, 0};
  JxlBasicInfo info{};
  while (true) {
    switch (JxlDecoderProcessInput(dec)) {
      case JXL_DEC_BASIC_INFO:
        if (JxlDecoderGetBasicInfo(dec, &info) != JXL_DEC_SUCCESS) {
          return std::unexpected(corrupt("basic info"));
        }
        if (frame == nullptr) return info;
        if (runner) {
          JxlResizableParallelRunnerSetThreads(
              runner.get(),
              JxlResizableParallelRunnerSuggestThreads(info.xsize, info.ysize));
        }
        break;
      case JXL_DEC_NEED_IMAGE_OUT_BUFFER: {
        *frame = Pixels::make(
            {static_cast<int>(info.xsize), static_cast<int>(info.ysize)});
        const std::size_t bytes =
            frame->stride * static_cast<std::size_t>(frame->size.height);
        if (JxlDecoderSetImageOutBuffer(dec, &format, frame->data.get(),
                                        bytes) != JXL_DEC_SUCCESS) {
          return std::unexpected(corrupt("output buffer"));
        }
        break;
      }
      case JXL_DEC_FULL_IMAGE:
      case JXL_DEC_SUCCESS:
        // The first frame is done: what follows (an animation) is not read.
        return info;
      case JXL_DEC_NEED_MORE_INPUT:
        return std::unexpected(corrupt("the file ends early"));
      default:
        return std::unexpected(corrupt("decoding failed"));
    }
  }
}

class JxlImageDecoder final : public Decoder {
 public:
  JxlImageDecoder(std::span<const std::byte> file, const JxlBasicInfo& info)
      : file_(file), alpha_(info.alpha_bits > 0 && !info.alpha_premultiplied) {
    size_ = {static_cast<int>(info.xsize), static_cast<int>(info.ysize)};
    orientation_ = static_cast<Orientation>(info.orientation);
  }

  bool regions() const override { return false; }
  std::string_view format() const override { return "jxl"; }

  std::expected<Pixels, Error> read(Rect region, Size out) override {
    const Rect cut = clip(region, size_);
    if (cut.empty() || out.empty()) return std::unexpected(emptyRead());
    Pixels frame;
    auto decoded = decode(file_, &frame);
    if (!decoded) return std::unexpected(decoded.error());
    if (frame.empty()) return std::unexpected(corrupt("no frame"));
    noteBytes(frame.stride * static_cast<std::size_t>(frame.size.height));
    if (alpha_) {
      for (int y = cut.y; y < cut.y + cut.height; ++y) {
        premultiply(frame.row(y) + static_cast<std::size_t>(cut.x) * 4,
                    cut.width);
      }
    }
    return cutOut(frame, cut, out);
  }

 private:
  std::span<const std::byte> file_;
  bool alpha_;
};

}  // namespace

bool isJxl(std::span<const std::byte> file) {
  using std::string_view_literals::operator""sv;
  return startsWith(file, "\xFF\x0A"sv) ||
         startsWith(file, "\0\0\0\x0CJXL \x0D\x0A\x87\x0A"sv);
}

std::expected<std::unique_ptr<Decoder>, Error> openJxl(
    std::span<const std::byte> file) {
  auto info = decode(file, nullptr);
  if (!info) return std::unexpected(info.error());
  if (info->orientation < 1 || info->orientation > 8) {
    info->orientation = JXL_ORIENT_IDENTITY;
  }
  return std::make_unique<JxlImageDecoder>(file, *info);
}

}  // namespace owl::image

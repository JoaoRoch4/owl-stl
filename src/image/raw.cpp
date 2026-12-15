// SPDX-License-Identifier: BSD-3-Clause
// owl::image: cameras' RAW photos on LibRaw (thread-safe build, raw_r),
// developed whole (at half size when the output fits in it: LibRaw holds four
// 16-bit channels a pixel while it develops, 192 MB for 24 MP at full size)
// and then cut.
#include <libraw/libraw.h>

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

// A picture LibRaw made in memory, freed by LibRaw.
using MadeHandle = CHandle<libraw_processed_image_t, LibRaw::dcraw_clear_mem>;

Error failure(int result) {
  const ErrorKind kind = result == LIBRAW_FILE_UNSUPPORTED
                             ? ErrorKind::kUnsupported
                             : ErrorKind::kCorrupt;
  return {kind, std::string("LibRaw: ") + libraw_strerror(result)};
}

// LibRaw over file, opened, the picture kept as stored (not turned).
std::expected<std::unique_ptr<LibRaw>, Error> openRawFile(
    std::span<const std::byte> file) {
  auto raw = std::make_unique<LibRaw>();
  const int result = raw->open_buffer(file.data(), file.size());
  if (result != LIBRAW_SUCCESS) return std::unexpected(failure(result));
  raw->imgdata.params.user_flip = 0;
  return raw;
}

// LibRaw's flip (0 none, 3 half a turn, 5 a quarter anticlockwise, 6 a
// quarter clockwise) as an EXIF orientation.
Orientation fromFlip(int flip) {
  switch (flip) {
    case 3:
      return Orientation::kRotate180;
    case 5:
      return Orientation::kRotate270;
    case 6:
      return Orientation::kRotate90;
    default:
      return Orientation::kNormal;
  }
}

class RawDecoder final : public Decoder {
 public:
  RawDecoder(std::span<const std::byte> file, const LibRaw& raw) : file_(file) {
    size_ = {raw.imgdata.sizes.width, raw.imgdata.sizes.height};
    orientation_ = fromFlip(raw.imgdata.sizes.flip);
  }

  bool regions() const override { return false; }
  std::string_view format() const override { return "raw"; }

  std::expected<Pixels, Error> read(Rect region, Size out) override {
    Rect cut = clip(region, size_);
    if (cut.empty() || out.empty()) return std::unexpected(emptyRead());
    auto raw = openRawFile(file_);
    if (!raw) return std::unexpected(raw.error());
    libraw_output_params_t& params = (*raw)->imgdata.params;
    params.output_bps = 8;
    params.use_camera_wb = 1;
    const bool half =
        out.width * 2 <= cut.width && out.height * 2 <= cut.height;
    params.half_size = half ? 1 : 0;
    int result = (*raw)->unpack();
    if (result == LIBRAW_SUCCESS) result = (*raw)->dcraw_process();
    if (result != LIBRAW_SUCCESS) return std::unexpected(failure(result));
    int error = 0;
    const MadeHandle made((*raw)->dcraw_make_mem_image(&error));
    if (!made || made->type != LIBRAW_IMAGE_BITMAP || made->bits != 8 ||
        made->colors != 3) {
      return std::unexpected(failure(made ? LIBRAW_UNSPECIFIED_ERROR : error));
    }
    (*raw)->recycle();  // The sensor data goes before the copy below.

    // RGB to RGBA, opaque.
    Pixels frame = Pixels::make({made->width, made->height});
    noteBytes(frame.stride * static_cast<std::size_t>(made->height) * 2);
    for (int y = 0; y < made->height; ++y) {
      const std::uint8_t* from =
          made->data + static_cast<std::size_t>(y) * made->width * 3;
      std::byte* to = frame.row(y);
      for (int x = 0; x < made->width; ++x) {
        for (int c = 0; c < 3; ++c) to[x * 4 + c] = std::byte{from[x * 3 + c]};
        to[x * 4 + 3] = std::byte{0xFF};
      }
    }
    if (half)
      cut = clip({cut.x / 2, cut.y / 2, cut.width / 2, cut.height / 2},
                 frame.size);
    if (cut.empty()) return std::unexpected(emptyRead());
    return cutOut(frame, cut, out);
  }

 private:
  std::span<const std::byte> file_;
};

}  // namespace

bool maybeRaw(std::span<const std::byte> file) {
  using std::string_view_literals::operator""sv;
  return startsWith(file, "II*\0"sv) || startsWith(file, "MM\0*"sv) ||
         startsWith(file, "IIRO"sv) || startsWith(file, "IIU\0"sv) ||
         startsWith(file, "FUJIFILMCCD-RAW"sv) ||
         startsWith(file, "ftypcrx "sv, 4);
}

std::expected<std::unique_ptr<Decoder>, Error> openRaw(
    std::span<const std::byte> file) {
  auto raw = openRawFile(file);
  if (!raw) return std::unexpected(raw.error());
  if ((*raw)->imgdata.sizes.width <= 0 || (*raw)->imgdata.sizes.height <= 0) {
    return std::unexpected(Error{ErrorKind::kUnsupported, "no camera picture"});
  }
  return std::make_unique<RawDecoder>(file, **raw);
}

}  // namespace owl::image

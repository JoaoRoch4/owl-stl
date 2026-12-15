// SPDX-License-Identifier: BSD-3-Clause
// owl::image: JPEG on libjpeg-turbo (SIMD), which reads a region without the
// whole picture: the IDCT scales by M/8, jpeg_crop_scanline() decodes only the
// columns asked for and jpeg_skip_scanlines() skips the rows above.
//
// libjpeg reports an error by calling error_exit(), which must not return:
// here it longjmp()s back to the setjmp() of the Decompress method that
// called the library, which holds no C++ object of its own; the RAII owner
// and whatever else owns memory live in the method's caller.
#include <algorithm>
#include <bit>
#include <csetjmp>
#include <cstddef>
#include <cstdint>
#include <cstdio>  // jpeglib.h needs FILE.
#include <expected>
#include <memory>
#include <span>
#include <string>
#include <string_view>

// After <cstdio> and <cstddef>: jpeglib.h needs FILE and size_t.
// clang-format off
#include <jpeglib.h>
// clang-format on

#include "formats.h"
#include "owl/image/decoder.h"
#include "owl/image/image.h"
#include "owl/image/orientation.h"
#include "owl/image/scale.h"

namespace owl::image {
namespace {

struct Header {
  Size size;
  J_COLOR_SPACE space = JCS_UNKNOWN;
  Orientation orientation = Orientation::kNormal;
};

// What to decode, at scale num/8: the rectangle of the scaled picture.
struct Cut {
  int num = 8;
  int left = 0;
  int top = 0;
  int right = 0;
  int bottom = 0;
};

// Where error_exit() jumps to, and what it said.
struct Failure {
  jpeg_error_mgr manager;
  std::jmp_buf jump;
  char message[JMSG_LENGTH_MAX];
};

[[noreturn]] void onError(j_common_ptr info) {
  auto* failure = static_cast<Failure*>(info->client_data);
  (*info->err->format_message)(info, failure->message);
  std::longjmp(failure->jump, 1);
}

// Warnings (a truncated file, extra bytes) are not printed to stderr.
void onMessage(j_common_ptr /*info*/) {}

/**
 * One libjpeg decompressor over a file, owned (the user, 2026-12-15: "Nas
 * bibliotecas em C, faz um wrapper raii"): the destructor destroys it,
 * whatever happened. Each method that calls the library sets its own
 * setjmp(), so error_exit()'s longjmp() lands back in that method and skips
 * only libjpeg's C frames, never a C++ destructor; the method then returns
 * false and message() says why.
 */
class Decompress {
 public:
  explicit Decompress(std::span<const std::byte> file) : file_(file) {
    info_.err = jpeg_std_error(&failure_.manager);
    failure_.manager.error_exit = onError;
    failure_.manager.output_message = onMessage;
    failure_.message[0] = '\0';
    info_.client_data = &failure_;
  }
  ~Decompress() {
    if (created_) jpeg_destroy_decompress(&info_);
  }
  Decompress(const Decompress&) = delete;
  Decompress& operator=(const Decompress&) = delete;

  /** The size, colour space and EXIF orientation. */
  [[nodiscard]] bool header(Header& header) {
    if (setjmp(failure_.jump) != 0) return false;
    begin();
    jpeg_save_markers(&info_, JPEG_APP0 + 1, 0xFFFF);
    jpeg_read_header(&info_, TRUE);
    header.size = {static_cast<int>(info_.image_width),
                   static_cast<int>(info_.image_height)};
    header.space = info_.jpeg_color_space;
    constexpr unsigned char kExif[] = {'E', 'x', 'i', 'f', 0, 0};
    for (jpeg_saved_marker_ptr marker = info_.marker_list; marker != nullptr;
         marker = marker->next) {
      if (marker->marker != JPEG_APP0 + 1 || marker->data_length < 6 ||
          !std::equal(kExif, kExif + 6, marker->data)) {
        continue;
      }
      header.orientation = exifOrientation(
          std::as_bytes(std::span(marker->data + 6, marker->data_length - 6)));
      break;
    }
    return true;
  }

  /** Decodes cut's rows into scaler, a scanline at a time through line. */
  [[nodiscard]] bool decode(const Cut& cut, RowScaler& scaler,
                            std::byte* line) {
    if (setjmp(failure_.jump) != 0) return false;
    begin();
    jpeg_read_header(&info_, TRUE);
    info_.out_color_space = JCS_EXT_RGBA;
    info_.scale_num = static_cast<unsigned int>(cut.num);
    info_.scale_denom = 8;
    jpeg_start_decompress(&info_);
    // The crop starts at an iMCU column: it may begin a little to the left.
    auto left = static_cast<JDIMENSION>(cut.left);
    auto width = static_cast<JDIMENSION>(cut.right - cut.left);
    if (width < info_.output_width) {
      jpeg_crop_scanline(&info_, &left, &width);
    }
    const std::size_t skip = static_cast<std::size_t>(cut.left) - left;
    if (cut.top > 0) {
      jpeg_skip_scanlines(&info_, static_cast<JDIMENSION>(cut.top));
    }
    JSAMPROW row = std::bit_cast<JSAMPROW>(line);
    while (info_.output_scanline < static_cast<JDIMENSION>(cut.bottom)) {
      if (jpeg_read_scanlines(&info_, &row, 1) != 1) break;
      scaler.push(line + skip * 4);
    }
    // A cut that ends above the last row stops here; the destructor aborts.
    return true;
  }

  /** What the library said on the last failure. */
  [[nodiscard]] std::string message() const { return failure_.message; }

 private:
  // Creates the decompressor once, over the file. Called after the caller's
  // setjmp(): jpeg_create_decompress() can fail too.
  void begin() {
    if (!created_) {
      jpeg_create_decompress(&info_);
      created_ = true;
    }
    // jpeg_mem_src() takes unsigned char: the same bytes.
    jpeg_mem_src(&info_, std::bit_cast<const unsigned char*>(file_.data()),
                 static_cast<unsigned long>(file_.size()));
  }

  std::span<const std::byte> file_;
  jpeg_decompress_struct info_{};
  Failure failure_{};
  bool created_ = false;
};

// The ceiling of a / b, for non-negative values.
int up(std::int64_t a, std::int64_t b) {
  return static_cast<int>((a + b - 1) / b);
}

class JpegDecoder final : public Decoder {
 public:
  JpegDecoder(std::span<const std::byte> file, const Header& header)
      : file_(file) {
    size_ = header.size;
    orientation_ = header.orientation;
  }

  bool regions() const override { return true; }
  std::string_view format() const override { return "jpeg"; }

  std::expected<Pixels, Error> read(Rect region, Size out) override {
    const int x0 = std::max(region.x, 0);
    const int y0 = std::max(region.y, 0);
    const int x1 = std::min(region.x + region.width, size_.width);
    const int y1 = std::min(region.y + region.height, size_.height);
    if (x1 <= x0 || y1 <= y0 || out.empty()) {
      return std::unexpected(
          Error{ErrorKind::kUnsupported, "empty region or output"});
    }
    // The smallest IDCT scale that still gives at least out's pixels.
    Cut cut;
    for (int num = 1; num <= 8; ++num) {
      if (up(std::int64_t{x1 - x0} * num, 8) >= out.width &&
          up(std::int64_t{y1 - y0} * num, 8) >= out.height) {
        cut.num = num;
        break;
      }
    }
    const int scaled_width = up(std::int64_t{size_.width} * cut.num, 8);
    const int scaled_height = up(std::int64_t{size_.height} * cut.num, 8);
    cut.left = x0 * cut.num / 8;
    cut.top = y0 * cut.num / 8;
    cut.right = std::min(up(std::int64_t{x1} * cut.num, 8), scaled_width);
    cut.bottom = std::min(up(std::int64_t{y1} * cut.num, 8), scaled_height);

    RowScaler scaler({cut.right - cut.left, cut.bottom - cut.top}, out);
    // Room for the cut and the iMCU column the crop may add on its left.
    const auto line = std::make_unique_for_overwrite<std::byte[]>(
        static_cast<std::size_t>(cut.right - cut.left + 64) * 4);
    Decompress jpeg(file_);
    if (!jpeg.decode(cut, scaler, line.get())) {
      return std::unexpected(Error{ErrorKind::kCorrupt, jpeg.message()});
    }
    // libjpeg fills the rows of a file cut short with grey (a warning); a
    // read that still stops short is an error.
    if (!scaler.done()) {
      return std::unexpected(
          Error{ErrorKind::kCorrupt, "the file ends before the region"});
    }
    return scaler.take();
  }

 private:
  std::span<const std::byte> file_;
};

}  // namespace

bool isJpeg(std::span<const std::byte> file) {
  return file.size() >= 3 && file[0] == std::byte{0xFF} &&
         file[1] == std::byte{0xD8} && file[2] == std::byte{0xFF};
}

std::expected<std::unique_ptr<Decoder>, Error> openJpeg(
    std::span<const std::byte> file) {
  Header header;
  Decompress jpeg(file);
  if (!jpeg.header(header)) {
    return std::unexpected(Error{ErrorKind::kCorrupt, jpeg.message()});
  }
  if (header.space == JCS_CMYK || header.space == JCS_YCCK) {
    return std::unexpected(
        Error{ErrorKind::kUnsupported, "CMYK JPEG is not decoded"});
  }
  if (header.size.empty()) {
    return std::unexpected(Error{ErrorKind::kCorrupt, "no picture size"});
  }
  return std::make_unique<JpegDecoder>(file, header);
}

}  // namespace owl::image

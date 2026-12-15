// SPDX-License-Identifier: BSD-3-Clause
// owl::image: PNG on libpng, read row by row. A region is read down to its
// last row only, scaled as the rows come (RowScaler), and the stream stays
// where it stopped: the next region below goes on from there, one above
// starts over. A huge picture is never held whole. Adam7 (interlaced) files
// need every pass before any row is final, so they are read whole.
//
// libpng reports an error by longjmp() to png_jmpbuf(): as in jpeg.cpp, each
// PngStream method that calls the library sets its own setjmp(), and the
// owners of memory live in its caller.
#include <png.h>

#include <algorithm>
#include <bit>
#include <csetjmp>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "formats.h"
#include "owl/image/decoder.h"
#include "owl/image/image.h"
#include "owl/image/orientation.h"
#include "owl/image/scale.h"

namespace owl::image {
namespace {

struct Header {
  Size size;
  bool interlaced = false;
  bool alpha = false;
  Orientation orientation = Orientation::kNormal;
};

/**
 * One libpng read over a file, owned (the user, 2026-12-15: "Nas
 * bibliotecas em C, faz um wrapper raii"): the destructor destroys the read
 * and info structs. Rows come out as RGBA8, straight alpha.
 */
class PngStream {
 public:
  explicit PngStream(std::span<const std::byte> file) : file_(file) {}
  ~PngStream() {
    if (png_ != nullptr) png_destroy_read_struct(&png_, &info_, nullptr);
  }
  PngStream(const PngStream&) = delete;
  PngStream& operator=(const PngStream&) = delete;

  /** Reads the header and sets the output to RGBA8. */
  [[nodiscard]] bool start(Header& header) {
    png_ =
        png_create_read_struct(PNG_LIBPNG_VER_STRING, this, onError, onWarning);
    if (png_ == nullptr) {
      message_ = "libpng: out of memory";
      return false;
    }
    info_ = png_create_info_struct(png_);
    if (info_ == nullptr) {
      message_ = "libpng: out of memory";
      return false;
    }
    if (setjmp(png_jmpbuf(png_)) != 0) return false;
    png_set_read_fn(png_, this, onRead);
    png_read_info(png_, info_);
    const png_byte type = png_get_color_type(png_, info_);
    const bool trns = png_get_valid(png_, info_, PNG_INFO_tRNS) != 0;
    header.size = {static_cast<int>(png_get_image_width(png_, info_)),
                   static_cast<int>(png_get_image_height(png_, info_))};
    header.interlaced =
        png_get_interlace_type(png_, info_) != PNG_INTERLACE_NONE;
    header.alpha = (type & PNG_COLOR_MASK_ALPHA) != 0 || trns;
    png_bytep exif = nullptr;
    png_uint_32 exif_size = 0;
    if (png_get_eXIf_1(png_, info_, &exif_size, &exif) != 0 &&
        exif != nullptr) {
      std::span<const unsigned char> tiff(exif, exif_size);
      // Some writers keep JPEG's "Exif\0\0" in front.
      constexpr unsigned char kExif[] = {'E', 'x', 'i', 'f', 0, 0};
      if (tiff.size() >= 6 && std::equal(kExif, kExif + 6, tiff.begin())) {
        tiff = tiff.subspan(6);
      }
      header.orientation = exifOrientation(std::as_bytes(tiff));
    }
    // Everything to 8-bit RGBA: palette and small greys expanded, tRNS to
    // alpha, 16 bits cut to 8, grey to RGB, and opaque alpha added.
    png_set_expand(png_);
    png_set_strip_16(png_);
    if ((type & PNG_COLOR_MASK_COLOR) == 0) png_set_gray_to_rgb(png_);
    if (!header.alpha) png_set_add_alpha(png_, 0xFF, PNG_FILLER_AFTER);
    // Adam7: libpng merges the passes (read whole, by png_read_image).
    png_set_interlace_handling(png_);
    png_read_update_info(png_, info_);
    return true;
  }

  /**
   * Rows top to bottom - 1 into scaler, columns left to right - 1 of each,
   * premultiplied when alpha; rows above top are read and dropped. row is
   * room for one whole row.
   */
  [[nodiscard]] bool feed(int top, int bottom, int left, int right, bool alpha,
                          RowScaler& scaler, std::byte* row) {
    if (setjmp(png_jmpbuf(png_)) != 0) return false;
    const auto bytes = std::bit_cast<png_bytep>(row);
    while (row_ < top) {
      png_read_row(png_, bytes, nullptr);
      ++row_;
    }
    std::byte* cut = row + static_cast<std::size_t>(left) * 4;
    while (row_ < bottom) {
      png_read_row(png_, bytes, nullptr);
      ++row_;
      if (alpha) premultiply(cut, right - left);
      scaler.push(cut);
    }
    return true;
  }

  /** Every pass of an interlaced file into rows (one pointer a row). */
  [[nodiscard]] bool whole(png_bytepp rows) {
    if (setjmp(png_jmpbuf(png_)) != 0) return false;
    png_read_image(png_, rows);
    row_ = static_cast<int>(png_get_image_height(png_, info_));
    return true;
  }

  /** The next row the stream gives. */
  [[nodiscard]] int row() const { return row_; }
  /** What libpng said on the last failure. */
  [[nodiscard]] const std::string& message() const { return message_; }

 private:
  [[noreturn]] static void onError(png_structp png, png_const_charp text) {
    static_cast<PngStream*>(png_get_error_ptr(png))->message_ = text;
    png_longjmp(png, 1);
  }
  // Warnings (an unknown chunk, a bad CRC in an ancillary one) are dropped.
  static void onWarning(png_structp /*png*/, png_const_charp /*text*/) {}

  // libpng reads through here, from the bytes in memory.
  static void onRead(png_structp png, png_bytep out, png_size_t count) {
    auto* self = static_cast<PngStream*>(png_get_io_ptr(png));
    if (count > self->file_.size() - self->at_) {
      png_error(png, "the file ends early");
    }
    std::memcpy(out, self->file_.data() + self->at_, count);
    self->at_ += count;
  }

  std::span<const std::byte> file_;
  std::size_t at_ = 0;
  png_structp png_ = nullptr;
  png_infop info_ = nullptr;
  int row_ = 0;
  std::string message_;
};

class PngDecoder final : public Decoder {
 public:
  PngDecoder(std::span<const std::byte> file, const Header& header)
      : file_(file), header_(header) {
    size_ = header.size;
    orientation_ = header.orientation;
  }

  bool regions() const override { return !header_.interlaced; }
  std::string_view format() const override { return "png"; }

  std::expected<Pixels, Error> read(Rect region, Size out) override {
    const int x0 = std::max(region.x, 0);
    const int y0 = std::max(region.y, 0);
    const int x1 = std::min(region.x + region.width, size_.width);
    const int y1 = std::min(region.y + region.height, size_.height);
    if (x1 <= x0 || y1 <= y0 || out.empty()) {
      return std::unexpected(
          Error{ErrorKind::kUnsupported, "empty region or output"});
    }
    if (header_.interlaced) return readWhole({x0, y0, x1 - x0, y1 - y0}, out);

    // A region above where the stream stopped starts it over.
    if (!stream_ || stream_->row() > y0) {
      auto fresh = restart();
      if (!fresh) return std::unexpected(fresh.error());
    }
    const std::size_t row_bytes = static_cast<std::size_t>(size_.width) * 4;
    if (!row_) row_ = std::make_unique_for_overwrite<std::byte[]>(row_bytes);
    RowScaler scaler({x1 - x0, y1 - y0}, out);
    noteBytes(row_bytes + scaler.bytes());
    if (!stream_->feed(y0, y1, x0, x1, header_.alpha, scaler, row_.get())) {
      const std::string message = stream_->message();
      stream_.reset();
      return std::unexpected(Error{ErrorKind::kCorrupt, message});
    }
    return scaler.take();
  }

 private:
  std::expected<void, Error> restart() {
    stream_ = std::make_unique<PngStream>(file_);
    Header header;
    if (!stream_->start(header)) {
      const std::string message = stream_->message();
      stream_.reset();
      return std::unexpected(Error{ErrorKind::kCorrupt, message});
    }
    return {};
  }

  // An interlaced file: the whole frame, then the region of it.
  std::expected<Pixels, Error> readWhole(Rect region, Size out) {
    auto fresh = restart();
    if (!fresh) return std::unexpected(fresh.error());
    Pixels frame = Pixels::make(size_);
    const auto rows =
        std::make_unique<png_bytep[]>(static_cast<std::size_t>(size_.height));
    for (int y = 0; y < size_.height; ++y) {
      rows[static_cast<std::size_t>(y)] =
          std::bit_cast<png_bytep>(frame.row(y));
    }
    RowScaler scaler(region.size(), out);
    noteBytes(frame.stride * static_cast<std::size_t>(size_.height) +
              scaler.bytes());
    const bool read = stream_->whole(rows.get());
    const std::string message = stream_->message();
    stream_.reset();
    if (!read) return std::unexpected(Error{ErrorKind::kCorrupt, message});
    for (int y = region.y; y < region.y + region.height; ++y) {
      std::byte* cut = frame.row(y) + static_cast<std::size_t>(region.x) * 4;
      if (header_.alpha) premultiply(cut, region.width);
      scaler.push(cut);
    }
    return scaler.take();
  }

  std::span<const std::byte> file_;
  Header header_;
  std::unique_ptr<PngStream> stream_;
  std::unique_ptr<std::byte[]> row_;
};

}  // namespace

bool isPng(std::span<const std::byte> file) {
  constexpr unsigned char kSignature[] = {0x89, 'P',  'N',  'G',
                                          '\r', '\n', 0x1A, '\n'};
  return file.size() >= 8 &&
         std::equal(
             kSignature, kSignature + 8, file.begin(),
             [](unsigned char a, std::byte b) { return std::byte{a} == b; });
}

std::expected<std::unique_ptr<Decoder>, Error> openPng(
    std::span<const std::byte> file) {
  PngStream stream(file);
  Header header;
  if (!stream.start(header)) {
    return std::unexpected(Error{ErrorKind::kCorrupt, stream.message()});
  }
  if (header.size.empty()) {
    return std::unexpected(Error{ErrorKind::kCorrupt, "no picture size"});
  }
  return std::make_unique<PngDecoder>(file, header);
}

}  // namespace owl::image

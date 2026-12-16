// SPDX-License-Identifier: BSD-3-Clause
// owl::image: GIF on giflib. A GIF frame is a rectangle painted over what
// the frames before it left, so each frame is composed on a canvas as
// browsers do: its transparent color lets the canvas show, and its disposal
// says what becomes of its rectangle before the next frame (left, cleared,
// or put back as it was).
#include <gif_lib.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "formats.h"
#include "owl/image/animation.h"
#include "owl/image/decoder.h"
#include "owl/image/image.h"

namespace owl::image {
namespace {

// The bytes giflib reads, and how far it got.
struct Reader {
  std::span<const std::byte> file;
  std::size_t at = 0;
};

// giflib's read callback: the next count bytes of the file, fewer at its end.
int readBytes(GifFileType* gif, GifByteType* out, int count) {
  auto* reader = static_cast<Reader*>(gif->UserData);
  const std::size_t left = reader->file.size() - reader->at;
  const std::size_t wanted = count > 0 ? static_cast<std::size_t>(count) : 0;
  const std::size_t taken = std::min(wanted, left);
  std::memcpy(out, reader->file.data() + reader->at, taken);
  reader->at += taken;
  return static_cast<int>(taken);
}

// A GifFileType, closed by DGifCloseFile (which takes an error out-parameter,
// so not a plain CHandle).
struct GifClose {
  void operator()(GifFileType* gif) const noexcept {
    int error = 0;
    DGifCloseFile(gif, &error);
  }
};
using GifHandle = std::unique_ptr<GifFileType, GifClose>;

Error failure(int code) {
  const char* words = GifErrorString(code);
  return {ErrorKind::kCorrupt,
          std::string("giflib: ") + (words != nullptr ? words : "error")};
}

// The whole file read into memory by giflib: every frame's indexes, each
// frame's extensions, the color maps. Never the RGBA pixels.
std::expected<GifHandle, Error> slurp(std::span<const std::byte> file) {
  Reader reader{file};
  int error = 0;
  GifHandle gif(DGifOpen(&reader, readBytes, &error));
  if (!gif) return std::unexpected(failure(error));
  if (DGifSlurp(gif.get()) != GIF_OK) {
    return std::unexpected(failure(gif->Error));
  }
  // The reader is gone with this function: nothing reads after the slurp.
  gif->UserData = nullptr;
  if (gif->ImageCount < 1 || gif->SWidth <= 0 || gif->SHeight <= 0) {
    return std::unexpected(Error{ErrorKind::kCorrupt, "giflib: no frame"});
  }
  return gif;
}

Pixels copyOf(const Pixels& pixels) {
  Pixels copy = Pixels::make(pixels.size);
  for (int y = 0; y < pixels.size.height; ++y) {
    std::memcpy(copy.row(y), pixels.row(y), copy.stride);
  }
  return copy;
}

// How many times a GIF plays: its NETSCAPE2.0 block's count, 0 forever;
// once without the block.
int loopsOf(const GifFileType& gif) {
  const auto search = [](const ExtensionBlock* blocks, int count) -> int {
    for (int i = 0; i + 1 < count; ++i) {
      const ExtensionBlock& app = blocks[i];
      const ExtensionBlock& data = blocks[i + 1];
      if (app.Function != APPLICATION_EXT_FUNC_CODE || app.ByteCount != 11 ||
          std::memcmp(app.Bytes, "NETSCAPE2.0", 11) != 0) {
        continue;
      }
      if (data.ByteCount >= 3 && data.Bytes[0] == 1) {
        return data.Bytes[1] | data.Bytes[2] << 8;
      }
    }
    return -1;
  };
  int loops = search(gif.ExtensionBlocks, gif.ExtensionBlockCount);
  if (loops < 0) {
    const SavedImage& first = gif.SavedImages[0];
    loops = search(first.ExtensionBlocks, first.ExtensionBlockCount);
  }
  return loops < 0 ? 1 : loops;
}

// The canvas the frames are painted on, one after the other.
class Composer {
 public:
  explicit Composer(const GifFileType& gif)
      : gif_(gif), canvas_(Pixels::make({gif.SWidth, gif.SHeight})) {
    reset();
  }

  [[nodiscard]] const Pixels& canvas() const { return canvas_; }
  [[nodiscard]] Size size() const { return canvas_.size; }

  // Back to an empty canvas, before the first frame.
  void reset() {
    for (int y = 0; y < canvas_.size.height; ++y) {
      std::memset(canvas_.row(y), 0, canvas_.stride);
    }
    disposal_ = DISPOSAL_UNSPECIFIED;
    saved_ = {};
  }

  // Paints frame index over what the earlier ones left; how long it shows.
  std::chrono::milliseconds draw(int index) {
    dispose();
    GraphicsControlBlock control{};
    control.DisposalMode = DISPOSAL_UNSPECIFIED;
    control.TransparentColor = NO_TRANSPARENT_COLOR;
    // No control block: shown at once, all of it opaque, left as it is.
    static_cast<void>(DGifSavedExtensionToGCB(
        const_cast<GifFileType*>(&gif_), index, &control));
    const SavedImage& image = gif_.SavedImages[index];
    const GifImageDesc& desc = image.ImageDesc;
    rect_ = {desc.Left, desc.Top, desc.Width, desc.Height};
    disposal_ = control.DisposalMode;
    // Put back as it was: the canvas before this frame.
    if (disposal_ == DISPOSE_PREVIOUS) saved_ = copyOf(canvas_);
    const ColorMapObject* colors =
        desc.ColorMap != nullptr ? desc.ColorMap : gif_.SColorMap;
    const Rect inside = clip(rect_, canvas_.size);
    if (colors != nullptr && image.RasterBits != nullptr && !inside.empty()) {
      for (int y = inside.y; y < inside.y + inside.height; ++y) {
        const GifByteType* indexes =
            image.RasterBits +
            static_cast<std::size_t>(y - desc.Top) *
                static_cast<std::size_t>(desc.Width) +
            static_cast<std::size_t>(inside.x - desc.Left);
        std::byte* out =
            canvas_.row(y) + static_cast<std::size_t>(inside.x) * 4;
        for (int x = 0; x < inside.width; ++x, out += 4) {
          const int color = indexes[x];
          if (color == control.TransparentColor ||
              color >= colors->ColorCount) {
            continue;
          }
          const GifColorType& rgb = colors->Colors[color];
          out[0] = static_cast<std::byte>(rgb.Red);
          out[1] = static_cast<std::byte>(rgb.Green);
          out[2] = static_cast<std::byte>(rgb.Blue);
          out[3] = std::byte{255};
        }
      }
    }
    return std::chrono::milliseconds(control.DelayTime * 10);
  }

 private:
  // What the frame before left its rectangle as, done before the next one.
  void dispose() {
    if (disposal_ == DISPOSE_BACKGROUND) {
      // Browsers clear to transparent, not to the background color.
      const Rect cleared = clip(rect_, canvas_.size);
      for (int y = cleared.y; y < cleared.y + cleared.height; ++y) {
        std::memset(canvas_.row(y) + static_cast<std::size_t>(cleared.x) * 4,
                    0, static_cast<std::size_t>(cleared.width) * 4);
      }
    } else if (disposal_ == DISPOSE_PREVIOUS && !saved_.empty()) {
      canvas_ = std::move(saved_);
      saved_ = {};
    }
  }

  const GifFileType& gif_;
  Pixels canvas_;
  int disposal_ = DISPOSAL_UNSPECIFIED;
  Rect rect_;
  Pixels saved_;
};

class GifDecoder final : public Decoder {
 public:
  GifDecoder(std::span<const std::byte> file, Size size) : file_(file) {
    size_ = size;
  }

  bool regions() const override { return false; }
  std::string_view format() const override { return "gif"; }

  std::expected<Pixels, Error> read(Rect region, Size out) override {
    const Rect cut = clip(region, size_);
    if (cut.empty() || out.empty()) return std::unexpected(emptyRead());
    auto gif = slurp(file_);
    if (!gif) return std::unexpected(gif.error());
    Composer composer(**gif);
    static_cast<void>(composer.draw(0));  // The first frame: no delay asked.
    noteBytes(composer.canvas().stride *
              static_cast<std::size_t>(size_.height));
    return cutOut(composer.canvas(), cut, out);
  }

 private:
  std::span<const std::byte> file_;
};

class GifAnimation final : public Animation {
 public:
  explicit GifAnimation(GifHandle gif)
      : gif_(std::move(gif)), composer_(*gif_) {
    size_ = composer_.size();
    frames_ = gif_->ImageCount;
    loops_ = loopsOf(*gif_);
  }

  std::expected<Frame, Error> next() override {
    if (index_ == 0) composer_.reset();
    const std::chrono::milliseconds delay = composer_.draw(index_);
    index_ = (index_ + 1) % frames_;
    return Frame{copyOf(composer_.canvas()), shownFor(delay)};
  }

  void rewind() override { index_ = 0; }

 private:
  GifHandle gif_;
  Composer composer_;
  int index_ = 0;
};

// A GIF's blocks, without decoding: the number of frames, counted up to
// enough (two tells an animation).
int countFrames(std::span<const std::byte> file, int enough) {
  const auto byte = [&file](std::size_t at) -> int {
    return at < file.size() ? std::to_integer<int>(file[at]) : -1;
  };
  // A color table of 2^(n+1) colors of three bytes, when its flag is on.
  const auto table = [](int flags) -> std::size_t {
    return (flags & 0x80) != 0 ? std::size_t{3} << ((flags & 7) + 1) : 0;
  };
  // A run of sub-blocks, each its length and then its bytes, to the 0 one.
  const auto skipBlocks = [&byte](std::size_t at) -> std::size_t {
    for (int length = byte(at); length > 0; length = byte(at)) {
      at += static_cast<std::size_t>(length) + 1;
    }
    return at + 1;
  };
  // The header (6), the screen descriptor (7) and the global color table.
  std::size_t at = 13 + table(byte(10));
  int frames = 0;
  while (at < file.size() && frames < enough) {
    const int kind = byte(at);
    if (kind == 0x2C) {  // An image: its descriptor, colors, LZW and data.
      ++frames;
      at = skipBlocks(at + 10 + table(byte(at + 9)) + 1);
    } else if (kind == 0x21) {  // An extension: its label, then its data.
      at = skipBlocks(at + 2);
    } else {
      break;  // The trailer (0x3B), or a broken file.
    }
  }
  return frames;
}

}  // namespace

bool isGif(std::span<const std::byte> file) {
  return startsWith(file, "GIF87a") || startsWith(file, "GIF89a");
}

std::expected<std::unique_ptr<Decoder>, Error> openGif(
    std::span<const std::byte> file) {
  if (file.size() < 10) {
    return std::unexpected(Error{ErrorKind::kCorrupt, "giflib: too short"});
  }
  // The screen's size, from the logical screen descriptor (little endian):
  // the canvas every frame is painted on.
  const Size size{
      std::to_integer<int>(file[6]) | std::to_integer<int>(file[7]) << 8,
      std::to_integer<int>(file[8]) | std::to_integer<int>(file[9]) << 8};
  if (size.empty()) {
    return std::unexpected(Error{ErrorKind::kCorrupt, "giflib: empty screen"});
  }
  return std::make_unique<GifDecoder>(file, size);
}

bool gifAnimated(std::span<const std::byte> file) {
  return countFrames(file, 2) > 1;
}

std::expected<std::unique_ptr<Animation>, Error> openGifAnimation(
    std::span<const std::byte> file) {
  auto gif = slurp(file);
  if (!gif) return std::unexpected(gif.error());
  return std::make_unique<GifAnimation>(std::move(*gif));
}

}  // namespace owl::image

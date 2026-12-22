// SPDX-License-Identifier: BSD-3-Clause
// owl::image: GIF on giflib. A GIF frame is a rectangle painted over what
// the frames before it left, so each frame is composed on a canvas as
// browsers do: its transparent color lets the canvas show, and its disposal
// says what becomes of its rectangle before the next frame (left, cleared,
// or put back as it was).
//
// The file is read as it plays, one row of one frame at a time: in memory
// are the canvas, what a "previous" disposal puts back, and a row, never
// every frame (DGifSlurp keeps all of them; a GIF of hundreds of frames
// would fill a phone). A GIF cut short, a download that stopped, plays the
// frames that came whole, and its first frame shows the rows that came.
#include <gif_lib.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "formats.h"
#include "owl/attributes.h"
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

Pixels copyOf(const Pixels& pixels) {
  Pixels copy = Pixels::make(pixels.size);
  for (int y = 0; y < pixels.size.height; ++y) {
    std::memcpy(copy.row(y), pixels.row(y), copy.stride);
  }
  return copy;
}

// The canvas the frames are painted on, one after the other, a row at a time.
class Composer {
 public:
  explicit Composer(Size screen) : canvas_(Pixels::make(screen)) { reset(); }

  [[nodiscard]] const Pixels& canvas() const OWL_LIFETIMEBOUND {
    return canvas_;
  }
  /** What it holds: the canvas, and the one a "previous" frame puts back. */
  [[nodiscard]] std::size_t bytes() const {
    return canvas_.stride * static_cast<std::size_t>(canvas_.size.height) +
           saved_.stride * static_cast<std::size_t>(saved_.size.height);
  }

  // Back to an empty canvas, before the first frame.
  void reset() {
    for (int y = 0; y < canvas_.size.height; ++y) {
      std::memset(canvas_.row(y), 0, canvas_.stride);
    }
    disposal_ = DISPOSAL_UNSPECIFIED;
    saved_ = {};
  }

  // A frame starts at rect: what the one before asked for its own rectangle
  // is done first.
  void begin(Rect rect, int disposal) {
    dispose();
    rect_ = rect;
    disposal_ = disposal;
    // Put back as it was: the canvas before this frame.
    if (disposal_ == DISPOSE_PREVIOUS) saved_ = copyOf(canvas_);
  }

  // Row y of the frame (counted from its top), its color indexes.
  void paintRow(int y, std::span<const GifByteType> indexes,
                const ColorMapObject* colors, int transparent) {
    const int top = rect_.y + y;
    if (colors == nullptr || top < 0 || top >= canvas_.size.height) return;
    const int from = std::max(rect_.x, 0);
    const int to = std::min(rect_.x + rect_.width, canvas_.size.width);
    std::byte* out = canvas_.row(top) + static_cast<std::size_t>(from) * 4;
    for (int x = from; x < to; ++x, out += 4) {
      const int color = indexes[static_cast<std::size_t>(x - rect_.x)];
      if (color == transparent || color >= colors->ColorCount) continue;
      const GifColorType& rgb = colors->Colors[color];
      out[0] = static_cast<std::byte>(rgb.Red);
      out[1] = static_cast<std::byte>(rgb.Green);
      out[2] = static_cast<std::byte>(rgb.Blue);
      out[3] = std::byte{255};
    }
  }

 private:
  // What the frame before left its rectangle as, done before the next one.
  void dispose() {
    if (disposal_ == DISPOSE_BACKGROUND) {
      // Browsers clear to transparent, not to the background color.
      const Rect cleared = clip(rect_, canvas_.size);
      for (int y = cleared.y; y < cleared.y + cleared.height; ++y) {
        std::memset(canvas_.row(y) + static_cast<std::size_t>(cleared.x) * 4, 0,
                    static_cast<std::size_t>(cleared.width) * 4);
      }
    } else if (disposal_ == DISPOSE_PREVIOUS && !saved_.empty()) {
      canvas_ = std::move(saved_);
      saved_ = {};
    }
  }

  Pixels canvas_;
  int disposal_ = DISPOSAL_UNSPECIFIED;
  Rect rect_;
  Pixels saved_;
};

// The rows of a frame in the order the file has them: top to bottom, or the
// four passes of an interlaced one (every 8th row from 0, every 8th from 4,
// every 4th from 2, every 2nd from 1).
struct Pass {
  int first;
  int step;
};
constexpr std::array<Pass, 4> kInterlaced{{{0, 8}, {4, 8}, {2, 4}, {1, 2}}};
constexpr std::array<Pass, 1> kStraight{{{0, 1}}};

// A GIF read from its start, frame after frame, as it plays.
class GifStream {
 public:
  static std::expected<GifStream, Error> open(std::span<const std::byte> file) {
    auto reader = std::make_unique<Reader>(Reader{file});
    int error = 0;
    GifHandle gif(DGifOpen(reader.get(), readBytes, &error));
    if (!gif) return std::unexpected(failure(error));
    if (gif->SWidth <= 0 || gif->SHeight <= 0) {
      return std::unexpected(
          Error{ErrorKind::kCorrupt, "giflib: empty screen"});
    }
    return GifStream(std::move(reader), std::move(gif));
  }

  [[nodiscard]] Size screen() const { return {gif_->SWidth, gif_->SHeight}; }
  /** The row a frame is read into: all this stream holds of the pixels. */
  [[nodiscard]] std::size_t bytes() const { return row_.capacity(); }

  // Paints the next frame on composer and gives how long it shows, or
  // nothing at the end of the file (or where it was cut). A frame cut in the
  // middle is painted as far as it came, and is the last.
  std::optional<std::chrono::milliseconds> paint(Composer& composer) {
    if (ended_) return std::nullopt;
    GraphicsControlBlock control{};
    control.DisposalMode = DISPOSAL_UNSPECIFIED;
    control.TransparentColor = NO_TRANSPARENT_COLOR;
    for (;;) {
      GifRecordType type = UNDEFINED_RECORD_TYPE;
      if (DGifGetRecordType(gif_.get(), &type) == GIF_ERROR) return end();
      if (type == EXTENSION_RECORD_TYPE) {
        if (!readExtension(control)) return end();
        continue;
      }
      // The trailer, or a record no GIF has.
      if (type != IMAGE_DESC_RECORD_TYPE) return end();
      if (DGifGetImageHeader(gif_.get()) == GIF_ERROR) return end();
      const std::chrono::milliseconds shown(control.DelayTime * 10);
      if (!readFrame(composer, control)) ended_ = true;
      return shown;
    }
  }

 private:
  GifStream(std::unique_ptr<Reader> reader, GifHandle gif)
      : reader_(std::move(reader)), gif_(std::move(gif)) {}

  std::nullopt_t end() {
    ended_ = true;
    return std::nullopt;
  }

  // An extension's blocks, kept when they are a frame's graphics control.
  bool readExtension(GraphicsControlBlock& control) {
    int code = 0;
    GifByteType* block = nullptr;
    if (DGifGetExtension(gif_.get(), &code, &block) == GIF_ERROR) return false;
    if (code == GRAPHICS_EXT_FUNC_CODE && block != nullptr && block[0] >= 4) {
      static_cast<void>(DGifExtensionToGCB(block[0], block + 1, &control));
    }
    while (block != nullptr) {
      if (DGifGetExtensionNext(gif_.get(), &block) == GIF_ERROR) return false;
    }
    return true;
  }

  // The frame whose header was just read, painted row by row; false when the
  // file broke off inside it.
  bool readFrame(Composer& composer, const GraphicsControlBlock& control) {
    const GifImageDesc& desc = gif_->Image;
    composer.begin({desc.Left, desc.Top, desc.Width, desc.Height},
                   control.DisposalMode);
    if (desc.Width <= 0 || desc.Height <= 0) return skipData();
    const ColorMapObject* colors =
        desc.ColorMap != nullptr ? desc.ColorMap : gif_->SColorMap;
    row_.resize(static_cast<std::size_t>(desc.Width));
    const std::span<const Pass> passes =
        desc.Interlace ? std::span<const Pass>(kInterlaced)
                       : std::span<const Pass>(kStraight);
    for (const Pass& pass : passes) {
      for (int y = pass.first; y < desc.Height; y += pass.step) {
        if (DGifGetLine(gif_.get(), row_.data(), desc.Width) == GIF_ERROR) {
          return false;
        }
        composer.paintRow(y, row_, colors, control.TransparentColor);
      }
    }
    return true;
  }

  // An empty frame's compressed data, read past.
  bool skipData() {
    int size = 0;
    GifByteType* block = nullptr;
    if (DGifGetCode(gif_.get(), &size, &block) == GIF_ERROR) return false;
    while (block != nullptr) {
      if (DGifGetCodeNext(gif_.get(), &block) == GIF_ERROR) return false;
    }
    return true;
  }

  std::unique_ptr<Reader> reader_;  // What giflib reads: outlives gif_.
  GifHandle gif_;
  std::vector<GifByteType> row_;
  bool ended_ = false;
};

// What a GIF's blocks tell without decoding: how many frames came whole
// (counted up to enough) and how many times it plays (its NETSCAPE2.0
// block's count, 0 forever; once without the block).
struct Survey {
  int frames = 0;
  int loops = 1;
};

Survey survey(std::span<const std::byte> file, int enough) {
  const auto byte = [&file](std::size_t at) -> int {
    return at < file.size() ? std::to_integer<int>(file[at]) : -1;
  };
  // A color table of 2^(n+1) colors of three bytes, when its flag is on.
  const auto table = [](int flags) -> std::size_t {
    return (flags & 0x80) != 0 ? std::size_t{3} << ((flags & 7) + 1) : 0;
  };
  // A run of sub-blocks, each its length and then its bytes, to the 0 one;
  // past the file's end when it was cut inside them.
  const auto skipBlocks = [&byte](std::size_t at) -> std::size_t {
    for (int length = byte(at); length > 0; length = byte(at)) {
      at += static_cast<std::size_t>(length) + 1;
    }
    return at + 1;
  };
  const auto isLoop = [&file, &byte](std::size_t at) {
    return byte(at + 1) == APPLICATION_EXT_FUNC_CODE && byte(at + 2) == 11 &&
           at + 14 <= file.size() &&
           std::memcmp(file.data() + at + 3, "NETSCAPE2.0", 11) == 0 &&
           byte(at + 14) >= 3 && byte(at + 15) == 1;
  };
  Survey found;
  // The header (6), the screen descriptor (7) and the global color table.
  std::size_t at = 13 + table(byte(10));
  while (at < file.size() && found.frames < enough) {
    const int kind = byte(at);
    if (kind == 0x2C) {  // An image: its descriptor, colors, LZW and data.
      at = skipBlocks(at + 10 + table(byte(at + 9)) + 1);
      if (at > file.size()) break;  // Cut inside it: not whole.
      ++found.frames;
    } else if (kind == 0x21) {  // An extension: its label, then its data.
      if (isLoop(at) && byte(at + 17) >= 0) {
        found.loops = byte(at + 16) | byte(at + 17) << 8;
      }
      at = skipBlocks(at + 2);
    } else {
      break;  // The trailer (0x3B), or a broken file.
    }
  }
  return found;
}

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
    auto stream = GifStream::open(file_);
    if (!stream) return std::unexpected(stream.error());
    Composer composer(stream->screen());
    // The first frame: its delay doesn't matter here.
    if (!stream->paint(composer)) {
      return std::unexpected(Error{ErrorKind::kCorrupt, "giflib: no frame"});
    }
    noteBytes(composer.bytes() + stream->bytes());
    return cutOut(composer.canvas(), cut, out);
  }

 private:
  std::span<const std::byte> file_;
};

class GifAnimation final : public Animation {
 public:
  GifAnimation(std::span<const std::byte> file, GifStream stream, Survey found)
      : file_(file), stream_(std::move(stream)), composer_(stream_.screen()) {
    size_ = stream_.screen();
    frames_ = found.frames;
    loops_ = found.loops;
  }

  std::expected<Frame, Error> next() override {
    if (index_ == 0 && played_) {
      if (auto again = restart(); !again) return std::unexpected(again.error());
    }
    std::optional<std::chrono::milliseconds> shown = stream_.paint(composer_);
    if (!shown) {
      // Fewer frames than the blocks promised (one broke): from the start.
      if (auto again = restart(); !again) return std::unexpected(again.error());
      shown = stream_.paint(composer_);
      if (!shown) {
        return std::unexpected(Error{ErrorKind::kCorrupt, "giflib: no frame"});
      }
      index_ = 0;
    }
    played_ = true;
    index_ = (index_ + 1) % frames_;
    return Frame{copyOf(composer_.canvas()), shownFor(*shown)};
  }

  void rewind() override { index_ = 0; }

 private:
  // The file read again from its first frame, on an empty canvas.
  std::expected<void, Error> restart() {
    auto stream = GifStream::open(file_);
    if (!stream) return std::unexpected(stream.error());
    stream_ = std::move(*stream);
    composer_.reset();
    return {};
  }

  std::span<const std::byte> file_;
  GifStream stream_;
  Composer composer_;
  int index_ = 0;
  bool played_ = false;
};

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
  return survey(file, 2).frames > 1;
}

std::expected<std::unique_ptr<Animation>, Error> openGifAnimation(
    std::span<const std::byte> file) {
  const Survey found = survey(file, std::numeric_limits<int>::max());
  if (found.frames < 2) {
    return std::unexpected(Error{ErrorKind::kUnsupported, "not an animation"});
  }
  auto stream = GifStream::open(file);
  if (!stream) return std::unexpected(stream.error());
  return std::make_unique<GifAnimation>(file, std::move(*stream), found);
}

}  // namespace owl::image

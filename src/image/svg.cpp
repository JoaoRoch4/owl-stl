// SPDX-License-Identifier: BSD-3-Clause
// owl::image: SVG on lunasvg. A vector picture has no pixels until it is
// drawn, so a region is drawn straight at the size asked (the matrix scales
// and moves the document), never drawn whole and cut: a zoomed region is as
// sharp as the screen. Animation is not drawn here: svgAnimated() tells the
// app to hand such a file to its own player.
#include <lunasvg/lunasvg.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <memory>
#include <span>
#include <string_view>

#include "formats.h"
#include "owl/image/decoder.h"
#include "owl/image/image.h"

namespace owl::image {
namespace {

// How far into a file its root is looked for: past the XML declaration,
// comments and a DOCTYPE, which come first.
constexpr std::size_t kSniffBytes = 64 * 1024;

std::string_view textOf(std::span<const std::byte> file) {
  // Bytes read as the characters they are: std::byte and char share their
  // size and alignment, and the span outlives the view.
  return {static_cast<const char*>(static_cast<const void*>(file.data())),
          file.size()};
}

bool isSpace(char c) {
  return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

// What may come before the root, each with how it ends.
struct Lead {
  std::string_view opens;
  std::string_view closes;
};
constexpr std::array<Lead, 3> kLeads{{
    {"<?", "?>"},          // the XML declaration, a processing instruction
    {"<!--", "-->"},       // a comment
    {"<!DOCTYPE", ">"},    // the DOCTYPE (an internal subset isn't expected)
}};

// The SVG and CSS words of an animation: SMIL elements and @keyframes.
constexpr std::array<std::string_view, 6> kAnimations{
    "<animate", "<animateTransform", "<animateColor",
    "<animateMotion", "<set", "@keyframes"};

class SvgDecoder final : public Decoder {
 public:
  SvgDecoder(std::unique_ptr<lunasvg::Document> document, Size size)
      : document_(std::move(document)) {
    size_ = size;
  }

  bool regions() const override { return true; }
  std::string_view format() const override { return "svg"; }

  std::expected<Pixels, Error> read(Rect region, Size out) override {
    const Rect cut = clip(region, size_);
    if (cut.empty() || out.empty()) return std::unexpected(emptyRead());
    Pixels pixels = Pixels::make(out);
    for (int y = 0; y < out.height; ++y) {
      std::memset(pixels.row(y), 0, pixels.stride);
    }
    noteBytes(pixels.stride * static_cast<std::size_t>(out.height));
    // lunasvg draws into the buffer as it is (premultiplied ARGB32 words).
    lunasvg::Bitmap canvas(static_cast<std::uint8_t*>(
                               static_cast<void*>(pixels.row(0))),
                           out.width, out.height,
                           static_cast<int>(pixels.stride));
    // Document units to the output: the scale of out over the region (the
    // document's own size in units is what size_ reports), then the
    // region's corner moved to the origin.
    const float unitsX = document_->width() / static_cast<float>(size_.width);
    const float unitsY =
        document_->height() / static_cast<float>(size_.height);
    const float sx = static_cast<float>(out.width) /
                     (static_cast<float>(cut.width) * unitsX);
    const float sy = static_cast<float>(out.height) /
                     (static_cast<float>(cut.height) * unitsY);
    const lunasvg::Matrix matrix(sx, 0, 0, sy,
                                 -static_cast<float>(cut.x) * unitsX * sx,
                                 -static_cast<float>(cut.y) * unitsY * sy);
    document_->render(canvas, matrix);
    toRgba(pixels);
    return pixels;
  }

 private:
  // Each ARGB32 word (in the machine's byte order) as RGBA bytes; both
  // premultiplied.
  static void toRgba(Pixels& pixels) {
    for (int y = 0; y < pixels.size.height; ++y) {
      std::byte* p = pixels.row(y);
      for (int x = 0; x < pixels.size.width; ++x, p += 4) {
        std::uint32_t word = 0;
        std::memcpy(&word, p, 4);
        p[0] = static_cast<std::byte>(word >> 16);
        p[1] = static_cast<std::byte>(word >> 8);
        p[2] = static_cast<std::byte>(word);
        p[3] = static_cast<std::byte>(word >> 24);
      }
    }
  }

  std::unique_ptr<lunasvg::Document> document_;
};

}  // namespace

bool isSvg(std::span<const std::byte> file) {
  std::string_view text = textOf(file.first(std::min(file.size(), kSniffBytes)));
  if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);  // UTF-8 BOM
  for (;;) {
    while (!text.empty() && isSpace(text.front())) text.remove_prefix(1);
    const auto lead = std::ranges::find_if(kLeads, [&text](const Lead& l) {
      return text.starts_with(l.opens);
    });
    if (lead == kLeads.end()) break;
    const std::size_t end = text.find(lead->closes, lead->opens.size());
    if (end == std::string_view::npos) return false;
    text.remove_prefix(end + lead->closes.size());
  }
  if (!text.starts_with("<svg") || text.size() < 5) return false;
  const char after = text[4];
  return isSpace(after) || after == '>' || after == '/';
}

std::expected<std::unique_ptr<Decoder>, Error> openSvg(
    std::span<const std::byte> file) {
  std::string_view text = textOf(file);
  // lunasvg's parser wants the first '<' at once: no UTF-8 BOM before it.
  if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);
  auto document = lunasvg::Document::loadFromData(text.data(), text.size());
  if (!document) {
    return std::unexpected(Error{ErrorKind::kCorrupt, "lunasvg: not an SVG"});
  }
  // The size in pixels: the document's width and height (its viewBox's
  // without them), a fraction rounded up so nothing is cut.
  const float width = document->width();
  const float height = document->height();
  if (!(width > 0) || !(height > 0)) {
    return std::unexpected(Error{ErrorKind::kCorrupt, "lunasvg: no size"});
  }
  const Size size{static_cast<int>(std::ceil(width)),
                  static_cast<int>(std::ceil(height))};
  return std::make_unique<SvgDecoder>(std::move(document), size);
}

bool svgAnimated(std::span<const std::byte> file) {
  if (!isSvg(file)) return false;
  const std::string_view text = textOf(file);
  return std::ranges::any_of(kAnimations, [&text](std::string_view word) {
    return text.find(word) != std::string_view::npos;
  });
}

}  // namespace owl::image

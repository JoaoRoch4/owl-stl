// SPDX-License-Identifier: BSD-3-Clause
// owl::image: ExrImg and ExrTex. OpenEXR reads and writes through streams, and
// throws: both stay in this file.
#include "owl/image/exr.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "owl/image/image.h"

#if OWL_IMAGE_EXR
#include <OpenEXR/ImfChannelList.h>
#include <OpenEXR/ImfFrameBuffer.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfIO.h>
#include <OpenEXR/ImfInputFile.h>
#include <OpenEXR/ImfOutputFile.h>
#endif

namespace owl::image {
namespace {

constexpr std::array kMagic{std::byte{0x76}, std::byte{0x2F}, std::byte{0x31},
                            std::byte{0x01}};

std::unexpected<Error> failed(ErrorKind kind, const std::string& why) {
  return std::unexpected(Error{.kind = kind, .message = "EXR: " + why});
}

#if OWL_IMAGE_EXR
constexpr ExrTex::Half kOne = 0x3C00;
/** The largest half float; the next one up is infinity. */
constexpr ExrTex::Half kLargest = 0x7BFF;
constexpr ExrTex::Half kSign = 0x8000;

/** A side longer than this is a broken header. */
constexpr int kLongest = 32768;

/** OpenEXR reads the bytes in memory through it. */
class Source final : public Imf::IStream {
 public:
  explicit Source(std::span<const std::byte> bytes)
      : IStream("memory"), bytes_(bytes) {}

  bool read(char to[], int count) override {
    const auto wanted = static_cast<std::size_t>(std::max(count, 0));
    if (wanted > bytes_.size() - at_) {
      throw std::runtime_error("the file ends early");
    }
    if (wanted > 0) std::memcpy(to, bytes_.subspan(at_).data(), wanted);
    at_ += wanted;
    return at_ < bytes_.size();
  }
  std::uint64_t tellg() override { return at_; }
  void seekg(std::uint64_t to) override {
    if (to > bytes_.size()) throw std::runtime_error("the file ends early");
    at_ = static_cast<std::size_t>(to);
  }

 private:
  std::span<const std::byte> bytes_;
  std::size_t at_ = 0;
};

/** OpenEXR writes a file in memory through it. */
class Sink final : public Imf::OStream {
 public:
  explicit Sink(std::vector<std::byte>& bytes)
      : OStream("memory"), bytes_(bytes) {}

  void write(const char from[], int count) override {
    const auto more = std::as_bytes(
        std::span(from, static_cast<std::size_t>(std::max(count, 0))));
    // It goes back to fill the table of where each line is.
    if (at_ + more.size() > bytes_.size()) bytes_.resize(at_ + more.size());
    std::ranges::copy(more, std::span(bytes_).subspan(at_).begin());
    at_ += more.size();
  }
  std::uint64_t tellp() override { return at_; }
  void seekp(std::uint64_t to) override {
    at_ = static_cast<std::size_t>(to);
    if (at_ > bytes_.size()) bytes_.resize(at_);
  }

 private:
  std::vector<std::byte>& bytes_;
  std::size_t at_ = 0;
};

/** Which of the file's channels each of a texel's is; empty for none. */
std::array<std::string, 4> channelsOf(const Imf::ChannelList& channels) {
  const auto known = [&](const char* name) {
    return channels.findChannel(name) != nullptr;
  };
  const std::string alpha = known("A") ? "A" : "";
  if (known("R") && known("G") && known("B")) return {"R", "G", "B", alpha};
  // One of any other name ("Y", "R", "V"), but the alpha.
  for (auto it = channels.begin(); it != channels.end(); ++it) {
    const std::string name = it.name();
    if (name != "A") return {name, name, name, alpha};
  }
  return {};
}

Size sizeOf(const Imf::InputFile& file) {
  const auto& window = file.header().dataWindow();
  // In 64 bits: a broken header's corners can be anywhere.
  const std::int64_t width = std::int64_t{window.max.x} - window.min.x + 1;
  const std::int64_t height = std::int64_t{window.max.y} - window.min.y + 1;
  if (width < 1 || height < 1 || width > kLongest || height > kLongest) {
    throw std::runtime_error("a size that can't be");
  }
  return {static_cast<int>(width), static_cast<int>(height)};
}

/** The channel c of texels, which are size, as OpenEXR takes it. */
Imf::Slice sliceOf(const ExrTex::Texel* texels, std::size_t c,
                   const Imath::Box2i& window, double missing) {
  const auto width = static_cast<std::size_t>(window.max.x - window.min.x) + 1;
  Imf::Slice slice =
      Imf::Slice::Make(Imf::HALF, &(*texels)[c], window, sizeof(ExrTex::Texel),
                       sizeof(ExrTex::Texel) * width);
  slice.fillValue = missing;
  return slice;
}
#endif

}  // namespace

ExrTex::ExrTex(Size size)
    : size_(size.empty() ? Size{} : size),
      texels_(static_cast<std::size_t>(size_.width) *
              static_cast<std::size_t>(size_.height)) {}

ExrImg::ExrImg(std::vector<std::byte> bytes, Size size)
    : bytes_(std::move(bytes)), size_(size) {}

bool ExrImg::looksLike(std::span<const std::byte> bytes) {
  return bytes.size() >= kMagic.size() &&
         std::ranges::equal(bytes.first(kMagic.size()), kMagic);
}

#if OWL_IMAGE_EXR
ExrImgResult ExrImg::read(std::vector<std::byte> bytes) {
  if (!looksLike(bytes)) {
    return failed(ErrorKind::kUnknownFormat, "not such a file");
  }
  try {
    Source source(bytes);
    const Imf::InputFile file(source);
    const Size size = sizeOf(file);
    return ExrImg(std::move(bytes), size);
  } catch (const std::exception& error) {
    return failed(ErrorKind::kCorrupt, error.what());
  }
}

ExrTexResult ExrImg::decode() const {
  try {
    Source source(bytes_);
    Imf::InputFile file(source);
    const auto names = channelsOf(file.header().channels());
    if (names[0].empty()) {
      return failed(ErrorKind::kUnsupported, "it has no color");
    }
    const auto window = file.header().dataWindow();
    ExrTex texture(sizeOf(file));
    const auto texels = texture.texels();
    // A name can be only once in a frame buffer: one channel goes to red, and
    // is copied after.
    const bool one = names[0] == names[1];
    Imf::FrameBuffer into;
    for (const std::size_t c : {0U, 1U, 2U}) {
      if (c == 0 || !one) {
        into.insert(names.at(c), sliceOf(texels.data(), c, window, 0));
      }
    }
    // One the file hasn't is filled with what it is missing.
    into.insert("A", sliceOf(texels.data(), 3, window, 1));
    file.setFrameBuffer(into);
    file.readPixels(window.min.y, window.max.y);
    for (ExrTex::Texel& texel : texels) {
      if (one) texel[1] = texel[2] = texel[0];
      // A sun in whole floats can be over what a half holds. Infinity would
      // spoil every pixel a GPU blends it with.
      for (ExrTex::Half& half : texel) {
        if ((half & ~kSign) == kLargest + 1) --half;
      }
    }
    return texture;
  } catch (const std::exception& error) {
    return failed(ErrorKind::kCorrupt, error.what());
  }
}

ExrImgResult ExrImg::store(const ExrTex& texture) {
  const Size size = texture.size();
  if (size.empty()) return failed(ErrorKind::kUnsupported, "no pixels");
  try {
    const auto texels = texture.texels();
    const bool opaque = std::ranges::all_of(
        texels, [](const ExrTex::Texel& texel) { return texel[3] == kOne; });
    Imf::Header header(size.width, size.height);
    header.compression() = Imf::ZIP_COMPRESSION;
    Imf::FrameBuffer from;
    const std::array names{"R", "G", "B", "A"};
    for (std::size_t c = 0; c < (opaque ? 3U : 4U); ++c) {
      header.channels().insert(names.at(c), Imf::Channel(Imf::HALF));
      from.insert(names.at(c),
                  sliceOf(texels.data(), c, header.dataWindow(), 0));
    }
    std::vector<std::byte> bytes;
    Sink sink(bytes);
    {
      Imf::OutputFile file(sink, header);
      file.setFrameBuffer(from);
      file.writePixels(size.height);
    }  // It writes where the lines are as it goes.
    return ExrImg(std::move(bytes), size);
  } catch (const std::exception& error) {
    return failed(ErrorKind::kUnsupported, error.what());
  }
}
#else
namespace {
constexpr const char* kWithout = "owl::image was built without OWL_IMAGE_EXR";
}  // namespace

ExrImgResult ExrImg::read(std::vector<std::byte> /*bytes*/) {
  return failed(ErrorKind::kUnsupported, kWithout);
}
ExrTexResult ExrImg::decode() const {
  return failed(ErrorKind::kUnsupported, kWithout);
}
ExrImgResult ExrImg::store(const ExrTex& /*texture*/) {
  return failed(ErrorKind::kUnsupported, kWithout);
}
#endif

}  // namespace owl::image

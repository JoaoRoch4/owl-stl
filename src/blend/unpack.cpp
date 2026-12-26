// SPDX-License-Identifier: BSD-3-Clause

#include "unpack.h"

#include <zstd.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <memory>
#include <span>
#include <string>
#include <utility>

#include "owl/blend/blendfile.h"

#if OWL_BLEND_GZIP
#include <zlib.h>
#endif

namespace owl::blend::detail {

namespace {

/** Far over any scene for a phone, and under what a broken file could ask. */
constexpr std::size_t kMost = std::size_t{2} << 30U;
constexpr std::size_t kStep = std::size_t{1} << 20U;

std::unexpected<Error> failed(const std::string& why) {
  return std::unexpected(Error{.message = "blend: " + why});
}

bool startsWith(std::span<const std::byte> file,
                std::span<const unsigned char> magic) {
  return file.size() >= magic.size() &&
         std::ranges::equal(file.first(magic.size()), std::as_bytes(magic));
}

/** Blender's are many frames, one after another, and a table at the end that
 * zstd skips by itself. */
Result<Bytes> unzstd(std::span<const std::byte> file) {
  const std::unique_ptr<ZSTD_DStream, decltype([](ZSTD_DStream* stream) {
                          ZSTD_freeDStream(stream);
                        })>
      stream(ZSTD_createDStream());
  if (!stream) return failed("out of memory");
  Bytes made;
  ZSTD_inBuffer in{.src = file.data(), .size = file.size(), .pos = 0};
  std::size_t left = 0;
  while (in.pos < in.size || left != 0) {
    const std::size_t before = made.size();
    if (before >= kMost) return failed("too large once unpacked");
    made.resize(before + std::max(kStep, before / 2));
    ZSTD_outBuffer out{
        .dst = made.data() + before, .size = made.size() - before, .pos = 0};
    const std::size_t read = in.pos;
    left = ZSTD_decompressStream(stream.get(), &out, &in);
    made.resize(before + out.pos);
    if (ZSTD_isError(left) != 0) return failed(ZSTD_getErrorName(left));
    // Nothing in and nothing out: the last frame is cut short.
    if (in.pos == read && out.pos == 0) return failed("the file ends early");
  }
  return made;
}

#if OWL_BLEND_GZIP
Result<Bytes> ungzip(std::span<const std::byte> file) {
  z_stream stream{};
  constexpr int kGzip = 16 + MAX_WBITS;
  if (inflateInit2(&stream, kGzip) != Z_OK) return failed("out of memory");
  const std::unique_ptr<z_stream,
                        decltype([](z_stream* one) { inflateEnd(one); })>
      owned(&stream);
  Bytes made;
  // zlib counts in 32 bits: a part at a time, both ways.
  int code = Z_OK;
  while (code != Z_STREAM_END) {
    if (stream.avail_in == 0) {
      const auto part = file.first(std::min(file.size(), kMost / 2));
      // zlib only reads it, though its old API has no const.
      stream.next_in = const_cast<Bytef*>(
          static_cast<const Bytef*>(static_cast<const void*>(part.data())));
      stream.avail_in = static_cast<uInt>(part.size());
      file = file.subspan(part.size());
    }
    const std::size_t before = made.size();
    if (before >= kMost) return failed("too large once unpacked");
    made.resize(before + kStep);
    stream.next_out =
        static_cast<Bytef*>(static_cast<void*>(made.data() + before));
    stream.avail_out = static_cast<uInt>(kStep);
    code = inflate(&stream, Z_NO_FLUSH);
    made.resize(before + kStep - stream.avail_out);
    if (code == Z_BUF_ERROR || (code == Z_OK && stream.avail_in == 0 &&
                                file.empty() && stream.avail_out != 0)) {
      return failed("the file ends early");
    }
    if (code != Z_OK && code != Z_STREAM_END) {
      return failed(stream.msg != nullptr ? stream.msg : "broken gzip");
    }
  }
  return made;
}
#else
Result<Bytes> ungzip(std::span<const std::byte> /*file*/) {
  return failed(
      "compressed with gzip, as Blender did before 3.0: open it in a newer one "
      "and save it again");
}
#endif

}  // namespace

bool zstdPacked(std::span<const std::byte> file) {
  constexpr std::array<unsigned char, 4> kFrame{0x28, 0xB5, 0x2F, 0xFD};
  return startsWith(file, kFrame);
}

bool gzipPacked(std::span<const std::byte> file) {
  constexpr std::array<unsigned char, 2> kMagic{0x1F, 0x8B};
  return startsWith(file, kMagic);
}

Result<Bytes> unpacked(Bytes file) {
  if (zstdPacked(file)) return unzstd(file);
  if (gzipPacked(file)) return ungzip(file);
  return file;
}

}  // namespace owl::blend::detail

// SPDX-License-Identifier: BSD-3-Clause

#include "file.h"

#include <algorithm>
#include <bit>
#include <charconv>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "owl/blend/blendfile.h"

namespace owl::blend::detail {

static_assert(std::endian::native == std::endian::little,
              "a .blend is read as it is, and today's are little-endian");

namespace {

std::unexpected<Error> failed(const std::string& why) {
  return std::unexpected(Error{.message = "blend: " + why});
}

/** Reads a file from one place on, and never past its end. */
class Reader {
 public:
  Reader(std::span<const std::byte> data, std::size_t at)
      : data_(data), at_(at) {}

  [[nodiscard]] bool ok() const { return ok_; }
  [[nodiscard]] std::size_t at() const { return at_; }

  template <typename T>
    requires std::integral<T>
  T number() {
    T made{};
    if (take(sizeof(T))) {
      std::memcpy(&made, data_.data() + at_ - sizeof(T), sizeof(T));
    }
    return made;
  }
  /** size bytes, as letters. */
  std::string_view letters(std::size_t size) {
    return take(size) ? view(at_ - size, size) : std::string_view{};
  }
  /** Letters up to a zero, which is skipped. */
  std::string_view word() {
    const auto rest = view(at_, data_.size() - at_);
    const std::size_t end = rest.find('\0');
    if (!ok_ || end == std::string_view::npos) {
      ok_ = false;
      return {};
    }
    at_ += end + 1;
    return rest.substr(0, end);
  }
  /** On to the next multiple of 4, counted from from. */
  void align(std::size_t from) { take((4 - (at_ - from) % 4) % 4); }
  void skip(std::size_t size) { take(size); }

 private:
  bool take(std::size_t size) {
    ok_ = ok_ && size <= data_.size() - at_;
    if (ok_) at_ += size;
    return ok_;
  }
  [[nodiscard]] std::string_view view(std::size_t at, std::size_t size) const {
    return {
        static_cast<const char*>(static_cast<const void*>(data_.data())) + at,
        size};
  }

  std::span<const std::byte> data_;
  std::size_t at_;
  bool ok_ = true;
};

std::optional<int> digits(std::string_view text) {
  int made = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), made);
  return error == std::errc{} && end == text.data() + text.size()
             ? std::optional(made)
             : std::nullopt;
}

/** The file's first bytes. */
struct Header {
  std::size_t size = 0;
  int version = 0;
  bool wide = false; /**< Since 5.0: counts in 64 bits. */
};

// "BLENDER-v405", or since 5.0 "BLENDER17-01v0502": its own length, the
// format's number and the version.
Result<Header> headerOf(std::span<const std::byte> data) {
  constexpr std::string_view kMagic = "BLENDER";
  Reader reader(data, 0);
  if (reader.letters(kMagic.size()) != kMagic) {
    return failed("this isn't a .blend file");
  }
  const std::string_view first = reader.letters(2);
  if (!reader.ok()) return failed("the file ends early");
  if (first[0] == '_') return failed("saved by a 32-bit Blender");
  Header made;
  char order = 0;
  std::optional<int> version;
  if (first[0] == '-') {
    order = first[1];
    version = digits(reader.letters(3));
    made.size = reader.at();
  } else {
    const auto size = digits(first);
    const std::string_view format = reader.letters(3);
    const std::string_view rest = reader.letters(5);
    if (!reader.ok() || size != static_cast<int>(reader.at())) {
      return failed("a header of an unknown kind");
    }
    if (format != "-01") return failed("newer than the ones known here");
    order = rest[0];
    version = digits(rest.substr(1));
    made.size = reader.at();
    made.wide = true;
  }
  if (order != 'v') return failed("saved by a big-endian computer");
  if (!version) return failed("its version isn't a number");
  made.version = *version;
  return made;
}

struct Name {
  std::string_view plain;
  int stars = 0;
  std::size_t count = 1;
};

/** "*mat[4]" and "(*update)()" taken apart. */
std::optional<Name> nameOf(std::string_view text) {
  Name made;
  const std::size_t start = text.find_first_not_of("(*");
  if (start == std::string_view::npos) return std::nullopt;
  made.stars = static_cast<int>(std::ranges::count(text.substr(0, start), '*'));
  text.remove_prefix(start);
  made.plain = text.substr(0, text.find_first_of("[)"));
  for (std::size_t open = text.find('['); open != std::string_view::npos;
       open = text.find('[', open + 1)) {
    const std::size_t close = text.find(']', open);
    if (close == std::string_view::npos) return std::nullopt;
    const auto many = digits(text.substr(open + 1, close - open - 1));
    if (!many || *many < 0) return std::nullopt;
    made.count *= static_cast<std::size_t>(*many);
  }
  return made;
}

/** The file's own list of structures (its DNA), at. */
std::optional<Error> readLayouts(File& file, std::size_t at) {
  Reader reader(file.data, at);
  const auto broken = [] {
    return Error{.message = "blend: its list of structures is broken"};
  };
  const auto part = [&](std::string_view tag) {
    reader.align(at);
    return reader.letters(4) == tag;
  };
  const auto many = [&] {
    // They are told apart by 16-bit numbers: more of them is no count.
    constexpr std::int32_t kMost = 1 << 16;
    const auto count = reader.number<std::int32_t>();
    return count < 0 || count > kMost ? std::size_t{0}
                                      : static_cast<std::size_t>(count);
  };
  const auto words = [&] {
    std::vector<std::string_view> made(many());
    for (auto& word : made) word = reader.word();
    return made;
  };
  if (reader.letters(4) != "SDNA" || !part("NAME")) return broken();
  const auto names = words();
  if (!part("TYPE")) return broken();
  const auto types = words();
  if (!part("TLEN")) return broken();
  std::vector<std::size_t> sizes(types.size());
  for (auto& size : sizes) size = reader.number<std::uint16_t>();
  if (!part("STRC")) return broken();

  file.layouts.resize(many());
  constexpr std::size_t kPointer = 8;
  for (auto& layout : file.layouts) {
    const auto type = reader.number<std::uint16_t>();
    const auto fields = reader.number<std::uint16_t>();
    if (!reader.ok() || type >= types.size()) return broken();
    layout.type = types[type];
    layout.size = sizes[type];
    std::size_t next = 0;
    for (std::size_t one = 0; one < fields; ++one) {
      const auto kind = reader.number<std::uint16_t>();
      const auto name = reader.number<std::uint16_t>();
      if (!reader.ok() || kind >= types.size() || name >= names.size()) {
        return broken();
      }
      const auto apart = nameOf(names[name]);
      if (!apart) return broken();
      const std::size_t item = apart->stars > 0 ? kPointer : sizes[kind];
      layout.fields.emplace(apart->plain, Field{.type = types[kind],
                                                .at = next,
                                                .item = item,
                                                .count = apart->count,
                                                .stars = apart->stars});
      next += item * apart->count;
    }
    // Blender pads its structures by hand: there is nothing between fields.
    if (next != layout.size) return broken();
    file.byType.emplace(layout.type, &layout);
  }
  if (!reader.ok()) return broken();
  for (auto& layout : file.layouts) {
    for (auto& [name, field] : layout.fields) {
      const auto found = file.byType.find(field.type);
      if (found != file.byType.end()) field.layout = found->second;
    }
  }
  return std::nullopt;
}

}  // namespace

const Block* File::find(std::uint64_t address, std::size_t owner) const {
  if (address == 0) return nullptr;
  const auto& near = owned[blocks[owner].owner];
  if (const auto found = near.find(address); found != near.end()) {
    return &blocks[found->second];
  }
  const auto found = ids.find(address);
  return found == ids.end() ? nullptr : &blocks[found->second];
}

Result<File> parse(Bytes data) {
  const auto header = headerOf(data);
  if (!header) return std::unexpected(header.error());
  File file;
  file.data = std::move(data);
  file.version = header->version;

  // Blocks, one after another, to the one called ENDB.
  struct Found {
    Block block;
    std::size_t layout = 0;
  };
  std::vector<Found> found;
  std::optional<std::size_t> dna;
  Reader reader(file.data, header->size);
  while (true) {
    Found one;
    auto& block = one.block;
    block.code = reader.letters(4);
    block.code = block.code.substr(0, block.code.find('\0'));
    std::int64_t layout = 0;
    std::int64_t size = 0;
    std::int64_t count = 0;
    if (header->wide) {
      layout = reader.number<std::int32_t>();
      block.address = reader.number<std::uint64_t>();
      size = reader.number<std::int64_t>();
      count = reader.number<std::int64_t>();
    } else {
      size = reader.number<std::int32_t>();
      block.address = reader.number<std::uint64_t>();
      layout = reader.number<std::int32_t>();
      count = reader.number<std::int32_t>();
    }
    if (!reader.ok()) return failed("the file ends early");
    if (block.code == "ENDB") break;
    if (size < 0 || count < 0 || layout < 0) return failed("a broken block");
    block.at = reader.at();
    block.size = static_cast<std::size_t>(size);
    block.count = static_cast<std::size_t>(count);
    one.layout = static_cast<std::size_t>(layout);
    reader.skip(block.size);
    if (!reader.ok()) return failed("the file ends early");
    if (block.code == "DNA1") {
      dna = block.at;
    } else {
      found.push_back(one);
    }
  }
  if (!dna) return failed("it has no list of its structures");
  if (auto error = readLayouts(file, *dna)) {
    return std::unexpected(std::move(*error));
  }

  file.blocks.reserve(found.size());
  file.owned.resize(found.size());
  std::size_t owner = 0;
  for (auto& [block, layout] : found) {
    const std::size_t index = file.blocks.size();
    if (layout >= file.layouts.size()) return failed("a broken block");
    block.layout = &file.layouts[layout];
    // The first of them is what Blender says of the blocks that hold no
    // structure; since 4.5 it is one of nothing.
    block.raw = layout == 0;
    if (block.layout->size == 0 && !block.raw) return failed("a broken block");
    block.count =
        block.raw ? 1 : std::min(block.count, block.size / block.layout->size);
    if (block.code != "DATA" || file.blocks.empty()) {
      owner = index;
      file.ids.emplace(block.address, index);
    } else {
      file.owned[owner].emplace(block.address, index);
    }
    block.owner = owner;
    file.blocks.push_back(block);
  }
  return file;
}

}  // namespace owl::blend::detail

// SPDX-License-Identifier: BSD-3-Clause

#include "owl/blend/blendfile.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "file.h"
#include "unpack.h"

namespace owl::blend {

namespace {

using detail::Block;
using detail::Field;
using detail::File;
using detail::Layout;

template <typename T>
double numberAt(const std::byte* from) {
  T made{};
  std::memcpy(&made, from, sizeof(T));
  return static_cast<double>(made);
}

/** The kinds of number Blender's structures have. */
struct Kind {
  std::string_view type;
  double (*read)(const std::byte*);
};
constexpr auto kKinds = std::to_array<Kind>({
    {.type = "float", .read = &numberAt<float>},
    {.type = "int", .read = &numberAt<std::int32_t>},
    {.type = "short", .read = &numberAt<std::int16_t>},
    {.type = "char", .read = &numberAt<std::int8_t>},
    {.type = "uchar", .read = &numberAt<std::uint8_t>},
    {.type = "ushort", .read = &numberAt<std::uint16_t>},
    {.type = "double", .read = &numberAt<double>},
    {.type = "int8_t", .read = &numberAt<std::int8_t>},
    {.type = "uint8_t", .read = &numberAt<std::uint8_t>},
    {.type = "bool", .read = &numberAt<std::uint8_t>},
    {.type = "int16_t", .read = &numberAt<std::int16_t>},
    {.type = "uint16_t", .read = &numberAt<std::uint16_t>},
    {.type = "int32_t", .read = &numberAt<std::int32_t>},
    {.type = "uint32_t", .read = &numberAt<std::uint32_t>},
    {.type = "int64_t", .read = &numberAt<std::int64_t>},
    {.type = "uint64_t", .read = &numberAt<std::uint64_t>},
});

const Field* fieldOf(const Layout* layout, std::string_view name) {
  if (layout == nullptr) return nullptr;
  const auto found = layout->fields.find(name);
  return found == layout->fields.end() ? nullptr : &found->second;
}

std::uint64_t addressAt(const File& file, std::size_t at) {
  std::uint64_t made = 0;
  std::memcpy(&made, file.data.data() + at, sizeof(made));
  return made;
}

/** What the pointer called name points to, if it is one and the file has it. */
const Block* blockOf(const File* file, const Layout* layout, std::size_t at,
                     std::size_t owner, std::string_view name) {
  const Field* field = fieldOf(layout, name);
  if (field == nullptr || field->stars == 0) return nullptr;
  return file->find(addressAt(*file, at + field->at), owner);
}

std::string lettersOf(std::span<const std::byte> from) {
  const std::string_view all(
      static_cast<const char*>(static_cast<const void*>(from.data())),
      from.size());
  return std::string(all.substr(0, all.find('\0')));
}

}  // namespace

std::string_view BlendStruct::type() const {
  return layout_ == nullptr ? std::string_view{} : layout_->type;
}

bool BlendStruct::has(std::string_view field) const {
  return fieldOf(layout_, field) != nullptr;
}

double BlendStruct::number(std::string_view field, std::size_t which,
                           double absent) const {
  const Field* found = fieldOf(layout_, field);
  if (found == nullptr || found->stars != 0 || which >= found->count) {
    return absent;
  }
  const auto* const kind = std::ranges::find(kKinds, found->type, &Kind::type);
  return kind == kKinds.end() ? absent
                              : kind->read(file_->data.data() + at_ +
                                           found->at + which * found->item);
}

std::string BlendStruct::text(std::string_view field) const {
  const Field* found = fieldOf(layout_, field);
  if (found == nullptr) return {};
  if (found->stars != 0) return lettersOf(bytes(field));
  return found->type != "char"
             ? std::string{}
             : lettersOf(std::span(file_->data)
                             .subspan(at_ + found->at, found->count));
}

std::string BlendStruct::name() const {
  const std::string kept =
      type() == "ID" ? text("name") : to("id").text("name");
  constexpr std::size_t kKind = 2;
  return kept.size() < kKind ? std::string{} : kept.substr(kKind);
}

BlendStruct BlendStruct::to(std::string_view field) const {
  return to(field, {});
}

BlendStruct BlendStruct::to(std::string_view field, std::string_view as) const {
  const Field* found = fieldOf(layout_, field);
  if (found == nullptr) return {};
  if (found->stars == 0) {
    return found->layout == nullptr
               ? BlendStruct{}
               : BlendStruct(file_, found->layout, at_ + found->at, owner_);
  }
  const Block* block = blockOf(file_, layout_, at_, owner_, field);
  if (block == nullptr) return {};
  const Layout* layout = block->raw ? found->layout : block->layout;
  if (!as.empty()) {
    const auto asked = file_->byType.find(as);
    layout = asked == file_->byType.end() ? nullptr : asked->second;
  }
  if (layout == nullptr || layout->size > block->size) return {};
  return {file_, layout, block->at, block->owner};
}

std::vector<BlendStruct> BlendStruct::list(std::string_view field) const {
  std::vector<BlendStruct> made;
  // No list is longer than the file has blocks: one that goes round ends.
  for (auto item = to(field).to("first");
       item && made.size() <= file_->blocks.size(); item = item.to("next")) {
    made.push_back(item);
  }
  return made;
}

std::vector<BlendStruct> BlendStruct::array(std::string_view field) const {
  const BlendStruct first = to(field);
  const Field* found = fieldOf(layout_, field);
  if (!first || found->stars == 0) return {};
  const Block* block = blockOf(file_, layout_, at_, owner_, field);
  const std::size_t size = first.layout_->size;
  std::vector<BlendStruct> made;
  made.reserve(block->size / size);
  for (std::size_t at = 0; at + size <= block->size; at += size) {
    made.push_back({file_, first.layout_, block->at + at, block->owner});
  }
  return made;
}

std::vector<BlendStruct> BlendStruct::pointers(std::string_view field) const {
  std::vector<BlendStruct> made;
  const Field* found = fieldOf(layout_, field);
  for (const auto address :
       numbers<std::uint64_t>(field, bytes(field).size())) {
    const Block* block = file_->find(address, owner_);
    const Layout* layout = block == nullptr
                               ? nullptr
                               : (block->raw ? found->layout : block->layout);
    made.push_back(layout == nullptr || layout->size > block->size
                       ? BlendStruct{}
                       : BlendStruct(file_, layout, block->at, block->owner));
  }
  return made;
}

std::span<const std::byte> BlendStruct::bytes(std::string_view field) const {
  const Block* block = blockOf(file_, layout_, at_, owner_, field);
  if (block == nullptr) return {};
  return std::span(file_->data).subspan(block->at, block->size);
}

BlendFile::BlendFile(std::unique_ptr<File> file) : file_(std::move(file)) {}
BlendFile::BlendFile(BlendFile&&) noexcept = default;
BlendFile& BlendFile::operator=(BlendFile&&) noexcept = default;
BlendFile::~BlendFile() = default;

bool BlendFile::looksLike(std::span<const std::byte> file) {
  // A compressed one says nothing more: open() tells.
  return lettersOf(file.first(std::min<std::size_t>(file.size(), 7))) ==
             "BLENDER" ||
         detail::zstdPacked(file) || detail::gzipPacked(file);
}

BlendFileResult BlendFile::open(Bytes file) {
  auto data = detail::unpacked(std::move(file));
  if (!data) return std::unexpected(std::move(data.error()));
  auto parsed = detail::parse(std::move(*data));
  if (!parsed) return std::unexpected(std::move(parsed.error()));
  return BlendFile(std::make_unique<File>(std::move(*parsed)));
}

int BlendFile::version() const { return file_->version; }

std::vector<BlendStruct> BlendFile::all(std::string_view kind) const {
  std::vector<BlendStruct> made;
  for (const auto& block : file_->blocks) {
    if (block.code == kind && block.count > 0) {
      made.push_back({file_.get(), block.layout, block.at, block.owner});
    }
  }
  return made;
}

BlendStruct BlendFile::global() const {
  const auto found = all("GLOB");
  return found.empty() ? BlendStruct{} : found.front();
}

}  // namespace owl::blend

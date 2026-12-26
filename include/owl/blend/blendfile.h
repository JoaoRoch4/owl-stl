// SPDX-License-Identifier: BSD-3-Clause
// owl::blend: Blender's own .blend files, read with neither Blender nor Qt (the
// user, 2026-12-26: "já faz o app e a STL entender o que é um arquivo .blend").
//
// A .blend is Blender's memory, written block by block, and the last of them
// says how each structure was laid out in the Blender that saved it. So one
// reader does for all: what a structure has is asked by its name, and is found
// wherever that version kept it. BlendFile is the file and BlendStruct one
// structure in it; BlendScene (blendscene.h) is what they mean.
#ifndef OWL_BLEND_BLENDFILE_H
#define OWL_BLEND_BLENDFILE_H

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "owl/attributes.h"

namespace owl::blend {

/** A file's bytes. */
using Bytes = std::vector<std::byte>;

/** What went wrong, in words. */
struct Error {
  std::string message;
};
/** What can fail: a T, or the Error why not. */
template <typename T>
using Result = std::expected<T, Error>;

class BlendFile;
/** A .blend, or why it couldn't be read. */
using BlendFileResult = Result<BlendFile>;

namespace detail {
struct Layout;
struct File;
}  // namespace detail

/**
 * One structure of the file: an Object, a Mesh, a list's item. What isn't there
 * (a field this Blender hadn't, a pointer to nothing) is none, 0 or empty, and
 * never an error, so asking for the next thing of it is safe. It is small and
 * copied freely; its BlendFile has to outlive it.
 */
class BlendStruct {
 public:
  BlendStruct() = default;

  /** Whether there is one. */
  explicit operator bool() const { return layout_ != nullptr; }
  friend bool operator==(const BlendStruct&, const BlendStruct&) = default;

  /** Its name in Blender's code: "Object", "MVert". */
  [[nodiscard]] std::string_view type() const;
  [[nodiscard]] bool has(std::string_view field) const;

  /** A field's number, or the which-th of an array's, whatever kind it is kept
   * as; absent if there is none. */
  [[nodiscard]] double number(std::string_view field, std::size_t which = 0,
                              double absent = 0) const;
  template <typename T>
    requires std::is_arithmetic_v<T> || std::is_enum_v<T>
  [[nodiscard]] T value(std::string_view field, std::size_t which = 0,
                        T absent = {}) const {
    return static_cast<T>(number(field, which, static_cast<double>(absent)));
  }
  /** Letters: a field that is an array of them, or that points to some. */
  [[nodiscard]] std::string text(std::string_view field) const;
  /** An ID's name, without the two letters of its kind ahead ("MECube"). */
  [[nodiscard]] std::string name() const;

  /** What a field is, or points to. */
  [[nodiscard]] BlendStruct to(std::string_view field) const;
  /** The same, taken as another structure: a void*'s. */
  [[nodiscard]] BlendStruct to(std::string_view field,
                               std::string_view as) const;
  /** The items of a ListBase. */
  [[nodiscard]] std::vector<BlendStruct> list(std::string_view field) const;
  /** What a field points to, one after another, as many as the file has. */
  [[nodiscard]] std::vector<BlendStruct> array(std::string_view field) const;
  /** What each pointer of an array of them points to: Mesh's mat. Some may be
   * none. */
  [[nodiscard]] std::vector<BlendStruct> pointers(std::string_view field) const;
  /** The bytes a field points to; for what is no structure. */
  [[nodiscard]] std::span<const std::byte> bytes(std::string_view field) const;
  /** The same as numbers: as many whole ones as there are, no more than most.
   */
  template <typename T>
    requires std::is_trivially_copyable_v<T>
  [[nodiscard]] std::vector<T> numbers(std::string_view field,
                                       std::size_t most) const {
    const auto from = bytes(field);
    std::vector<T> made(std::min(most, from.size() / sizeof(T)));
    if (!made.empty()) {
      std::memcpy(made.data(), from.data(), made.size() * sizeof(T));
    }
    return made;
  }

 private:
  friend class BlendFile;
  BlendStruct(const detail::File* file, const detail::Layout* layout,
              std::size_t at, std::size_t owner)
      : file_(file), layout_(layout), at_(at), owner_(owner) {}

  const detail::File* file_ = nullptr;
  const detail::Layout* layout_ = nullptr;
  std::size_t at_ = 0;    /**< Where it is in the file. */
  std::size_t owner_ = 0; /**< The ID whose blocks it is among. */
};

/** A .blend file, from Blender 2.5 on, saved by any 64-bit computer. */
class BlendFile {
 public:
  /** Whether file starts as one does, compressed or not. */
  [[nodiscard]] static bool looksLike(std::span<const std::byte> file);
  /** Compressed ones too: zstd, and gzip (Blender's before 3.0) where this was
   * built with zlib. */
  [[nodiscard]] static BlendFileResult open(Bytes file);

  BlendFile(BlendFile&&) noexcept;
  BlendFile& operator=(BlendFile&&) noexcept;
  BlendFile(const BlendFile&) = delete;
  BlendFile& operator=(const BlendFile&) = delete;
  ~BlendFile();

  /** The Blender that saved it: 293 is 2.93, 502 is 5.2. */
  [[nodiscard]] int version() const;
  /** Every ID of a kind, by its two letters: "OB" are the objects, "ME" the
   * meshes, "MA" the materials, "IM" the images, "SC" the scenes. */
  [[nodiscard]] std::vector<BlendStruct> all(std::string_view kind) const
      OWL_LIFETIMEBOUND;
  /** What the file says of itself: the scene it was left on (curscene). */
  [[nodiscard]] BlendStruct global() const OWL_LIFETIMEBOUND;

 private:
  explicit BlendFile(std::unique_ptr<detail::File> file);
  std::unique_ptr<detail::File> file_;
};

}  // namespace owl::blend

#endif  // OWL_BLEND_BLENDFILE_H

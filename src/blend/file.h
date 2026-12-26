// SPDX-License-Identifier: BSD-3-Clause
// owl::blend, inside: what BlendFile knows of a file once it is open.
#ifndef OWL_BLEND_FILE_H
#define OWL_BLEND_FILE_H

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "owl/blend/blendfile.h"

namespace owl::blend::detail {

/** One field of a structure, as this file's Blender laid it out. */
struct Field {
  std::string_view type;          /**< What it is, or points to. */
  std::size_t at = 0;             /**< From the structure's start. */
  std::size_t item = 0;           /**< One of them, in bytes. */
  std::size_t count = 1;          /**< How many: an array's. */
  int stars = 0;                  /**< 0 for a value, 1 for a pointer. */
  const Layout* layout = nullptr; /**< type's, if it is a structure. */
};

struct Layout {
  std::string_view type;
  std::size_t size = 0;
  std::unordered_map<std::string_view, Field> fields;
};

/** A piece of Blender's memory. */
struct Block {
  std::string_view code;     /**< An ID's two letters, or "DATA" for its own. */
  std::uint64_t address = 0; /**< Where it was: what the pointers say. */
  const Layout* layout = nullptr;
  std::size_t at = 0;
  std::size_t size = 0;
  std::size_t count = 0; /**< How many structures it holds. */
  std::size_t owner = 0; /**< The ID block it comes after, or itself. */
  bool raw = false;      /**< Its layout says nothing: numbers, or letters. */
};

struct File {
  Bytes data;
  int version = 0;
  std::vector<Layout> layouts;
  std::unordered_map<std::string_view, const Layout*> byType;
  std::vector<Block> blocks;
  /** An address is only its ID's: another may have been given the same one,
   * once the first was free. The IDs' own are everyone's. */
  std::unordered_map<std::uint64_t, std::size_t> ids;
  std::vector<std::unordered_map<std::uint64_t, std::size_t>> owned;

  [[nodiscard]] const Block* find(std::uint64_t address,
                                  std::size_t owner) const;
};

[[nodiscard]] Result<File> parse(Bytes data);

}  // namespace owl::blend::detail

#endif  // OWL_BLEND_FILE_H

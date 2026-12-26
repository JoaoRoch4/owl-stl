// SPDX-License-Identifier: BSD-3-Clause
// owl::bake: files whole, in and out.
#ifndef OWL_BAKE_FILES_H
#define OWL_BAKE_FILES_H

#include <cstddef>
#include <filesystem>
#include <span>

#include "owl/model/model.h"

namespace owl::bake {

/** A file's bytes, or why there are none. */
using BytesResult = model::Result<model::Bytes>;
/** Done, or why not. */
using Done = model::Result<void>;

[[nodiscard]] BytesResult readFile(const std::filesystem::path& path);
[[nodiscard]] Done writeFile(const std::filesystem::path& path,
                             std::span<const std::byte> bytes);

}  // namespace owl::bake

#endif  // OWL_BAKE_FILES_H

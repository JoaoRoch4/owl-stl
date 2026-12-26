// SPDX-License-Identifier: BSD-3-Clause
// A .blend and the pictures it names, for the converters.
#ifndef OWL_BAKE_BLENDFILES_H
#define OWL_BAKE_BLENDFILES_H

#include <filesystem>

#include "owl/bake/files.h"
#include "owl/blend/blendscene.h"
#include "owl/model/model.h"

namespace owl::bake {

[[nodiscard]] model::Result<blend::BlendScene> openBlend(
    const std::filesystem::path& path);

/** The whole file of one of blend's pictures: its own, or the one beside it. An
 * EXR of the same name comes first. */
[[nodiscard]] BytesResult fileOf(const blend::Picture& picture,
                                 const std::filesystem::path& blend);

}  // namespace owl::bake

#endif  // OWL_BAKE_BLENDFILES_H

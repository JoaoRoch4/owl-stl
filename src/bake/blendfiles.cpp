// SPDX-License-Identifier: BSD-3-Clause

#include "blendfiles.h"

#include <algorithm>
#include <expected>
#include <filesystem>
#include <string>
#include <system_error>
#include <utility>

#include "owl/bake/files.h"
#include "owl/blend/blendscene.h"
#include "owl/model/model.h"

namespace owl::bake {

model::Result<blend::BlendScene> openBlend(const std::filesystem::path& path) {
  return readFile(path).and_then([&](model::Bytes file) {
    return blend::BlendScene::open(std::move(file))
        .transform_error([&](const blend::Error& error) {
          return model::Error{.message = path.string() + ": " + error.message};
        });
  });
}

BytesResult fileOf(const blend::Picture& picture,
                   const std::filesystem::path& blend) {
  if (!picture.packed.empty()) {
    return model::Bytes(picture.packed.begin(), picture.packed.end());
  }
  std::string path = picture.path;
  if (path.empty()) {
    return std::unexpected(model::Error{.message = "it was made in Blender"});
  }
  // Saved by Blender on Windows, too.
  std::ranges::replace(path, '\\', '/');
  const std::filesystem::path file = path.starts_with("//")
                                         ? blend.parent_path() / path.substr(2)
                                         : std::filesystem::path(path);
  std::filesystem::path exr = file;
  exr.replace_extension(".exr");
  std::error_code none;
  return readFile(std::filesystem::exists(exr, none) ? exr : file);
}

}  // namespace owl::bake

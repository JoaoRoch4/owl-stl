// SPDX-License-Identifier: BSD-3-Clause
// owl::image: which animation decoder a file gets.

#include "owl/image/animation.h"

namespace owl::image {

std::expected<std::unique_ptr<Animation>, Error> openAnimation(
    std::span<const std::byte> /*file*/) {
  return std::unexpected(Error{ErrorKind::kUnsupported, "no animation"});
}

bool animated(std::span<const std::byte> /*file*/) { return false; }

}  // namespace owl::image

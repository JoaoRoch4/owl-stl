// SPDX-License-Identifier: BSD-3-Clause
// owl::blend, inside: a compressed .blend, whole.
#ifndef OWL_BLEND_UNPACK_H
#define OWL_BLEND_UNPACK_H

#include <cstddef>
#include <span>

#include "owl/blend/blendfile.h"

namespace owl::blend::detail {

[[nodiscard]] bool zstdPacked(std::span<const std::byte> file);
[[nodiscard]] bool gzipPacked(std::span<const std::byte> file);
/** file as it was before it was compressed, or as it is if it wasn't. */
[[nodiscard]] Result<Bytes> unpacked(Bytes file);

}  // namespace owl::blend::detail

#endif  // OWL_BLEND_UNPACK_H

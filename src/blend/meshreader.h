// SPDX-License-Identifier: BSD-3-Clause
// owl::blend, inside: a Mesh out of Blender's, whichever version wrote it.
#ifndef OWL_BLEND_MESHREADER_H
#define OWL_BLEND_MESHREADER_H

#include <optional>

#include "owl/blend/blendfile.h"
#include "owl/blend/blendscene.h"

namespace owl::blend::detail {

/** mesh, an "ME" of file's. sharp: the angle from which an edge is a sharp one,
 * where the object says so (the "Smooth by Angle" modifier). */
[[nodiscard]] Mesh readMesh(const BlendFile& file, const BlendStruct& mesh,
                            std::optional<float> sharp);

}  // namespace owl::blend::detail

#endif  // OWL_BLEND_MESHREADER_H

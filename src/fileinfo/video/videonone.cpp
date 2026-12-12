// SPDX-License-Identifier: BSD-3-Clause

// owl::fileinfo::video::probe() when owl::fileinfo is built without
// FFmpeg (OWL_FFMPEG OFF, which the configure warns about): nothing
// is read, so a window shows a video as a file without video fields.

#include "owl/fileinfo/video/videoinfo.h"

namespace owl::fileinfo::video {

std::optional<VideoInfoData> probe(std::string_view /*location*/,
                                   const ProbeOptions& /*options*/) {
  return std::nullopt;
}

}  // namespace owl::fileinfo::video

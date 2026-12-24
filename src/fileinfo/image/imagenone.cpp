// SPDX-License-Identifier: BSD-3-Clause
// Without Exiv2 no picture says anything (OWL_EXIV2 off).

#include "owl/fileinfo/image/imageinfo.h"

namespace owl::fileinfo::image {

std::optional<ImageInfoData> probe(std::string_view /*location*/) {
  return std::nullopt;
}

}  // namespace owl::fileinfo::image

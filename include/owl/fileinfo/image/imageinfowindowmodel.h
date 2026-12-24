// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_FILEINFO_IMAGE_IMAGEINFOWINDOWMODEL_H
#define OWL_FILEINFO_IMAGE_IMAGEINFOWINDOWMODEL_H

#include "owl/attributes.h"
#include "owl/fileinfo/image/imageinfo.h"
#include "owl/fileinfo/mediainfowindowmodel.h"

namespace owl::fileinfo::image {

/**
 * The info window of a picture: the picture itself, the camera, the place
 * and all else Exiv2 read, over MediaInfoWindowModel. Each section opens only
 * when the picture has one of its fields.
 */
class ImageInfoWindowModel : public MediaInfoWindowModel {
 public:
  /** media: data's own (ImageInfoData::media), with the tags added. */
  ImageInfoWindowModel(FileInfoData file, MediaInfoData media,
                       ImageInfoData data);

  int Show() override;
  [[nodiscard]] Kind kind() const override { return Kind::kImage; }

  [[nodiscard]] virtual bool HasPicture() const;
  virtual void ShowPicture();

 protected:
  [[nodiscard]] const ImageInfoData& image() const OWL_LIFETIMEBOUND {
    return image_;
  }

 private:
  ImageInfoData image_;
};

}  // namespace owl::fileinfo::image

#endif  // OWL_FILEINFO_IMAGE_IMAGEINFOWINDOWMODEL_H

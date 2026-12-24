// SPDX-License-Identifier: BSD-3-Clause

#include "owl/fileinfo/image/imageinfowindowmodel.h"

#include <utility>

namespace owl::fileinfo::image {

ImageInfoWindowModel::ImageInfoWindowModel(FileInfoData file,
                                           MediaInfoData media,
                                           ImageInfoData data)
    : MediaInfoWindowModel(std::move(file), std::move(media)),
      image_(std::move(data)) {}

int ImageInfoWindowModel::Show() {
  resetShown();
  ShowHeader();
  if (HasPicture()) {
    BeginSection(Section::kPicture);
    ShowPicture();
    EndSection();
  }
  ShowCameraIfHave(image_);
  ShowPlaceIfHave(image_);
  ShowCommentIfHave();
  ShowTagsSubMenuIfHave();
  ShowMetadataIfHave(image_);
  ShowFileSectionIfHave();
  return shown();
}

bool ImageInfoWindowModel::HasPicture() const {
  return (image_.width && image_.height) || image_.orientation ||
         image_.colorSpace || image_.iccProfile || image_.taken ||
         image_.author || media().copyright || media().rating ||
         media().colorLabel || media().creatorTool;
}

void ImageInfoWindowModel::ShowPicture() {
  if (image_.width && image_.height) {
    ShowValue(Field::kResolution,
              Dimensions{.width = *image_.width, .height = *image_.height});
  }
  ShowIfSet(Field::kTaken, image_.taken);
  ShowIfSet(Field::kArtist, image_.author);
  ShowCopyright();
  ShowRating();
  ShowColorLabel();
  ShowIfSet(Field::kOrientation, image_.orientation);
  ShowIfSet(Field::kColorSpace, image_.colorSpace);
  ShowIfSet(Field::kIccProfile, image_.iccProfile);
  ShowCreatorTool();
}

}  // namespace owl::fileinfo::image

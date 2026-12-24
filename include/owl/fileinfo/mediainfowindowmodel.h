// SPDX-License-Identifier: BSD-3-Clause

#ifndef OWL_FILEINFO_MEDIAINFOWINDOWMODEL_H
#define OWL_FILEINFO_MEDIAINFOWINDOWMODEL_H

#include "owl/attributes.h"
#include "owl/fileinfo/fileinfowindowmodel.h"
#include "owl/fileinfo/image/imageinfo.h"

namespace owl::fileinfo {

/**
 * The info window of media (images, videos, audio): what every kind can
 * carry, the comment and the tags, over FileInfoWindowModel. For video and
 * audio, Exiv2 can read XMP from a sidecar file (name.xmp), which is where
 * rating, label and tags usually live for them.
 */
class MediaInfoWindowModel : public FileInfoWindowModel {
 public:
  MediaInfoWindowModel(FileInfoData file, MediaInfoData media);

  /** The media's title tag, else the file's name. */
  void ShowTitle() override;
  void ShowSubTitle() override;

  // The dates are every file's: FileInfoWindowModel's File section.

  // Shared metadata: every media type can carry it.
  virtual void ShowCopyright();    // Exif.Image.Copyright / Xmp.dc.rights /
                                   // TagLib "COPYRIGHT" / ffmpeg "copyright"
  virtual void ShowRating();       // Xmp.xmp.Rating / Exif.Image.Rating /
                                   // ID3v2 POPM rating() (0..255)
  virtual void ShowColorLabel();   // Xmp.xmp.Label: red, green...
  virtual void ShowCreatorTool();  // Exif.Image.Software / Xmp.xmp.CreatorTool
                                   // / ffmpeg "encoder" / TagLib "ENCODING"

  [[nodiscard]] virtual bool HasComment() const;
  [[nodiscard]] virtual bool HasTags() const;

  virtual void ShowComment();
  virtual void ShowTagsSubMenu();

  // What the shot says, a picture's or a video's (image::ImageInfoData).
  [[nodiscard]] static bool HasCamera(const image::ImageInfoData& shot);
  [[nodiscard]] static bool HasPlace(const image::ImageInfoData& shot);
  virtual void ShowCamera(const image::ImageInfoData& shot);
  virtual void ShowPlace(const image::ImageInfoData& shot);
  virtual void ShowMetadata(const image::ImageInfoData& shot);

  // Non-virtual on purpose: fixed flow for every media type (Template
  // Method).
  void ShowCameraIfHave(const image::ImageInfoData& shot);
  void ShowPlaceIfHave(const image::ImageInfoData& shot);
  void ShowMetadataIfHave(const image::ImageInfoData& shot);
  void ShowCommentIfHave();
  void ShowTagsSubMenuIfHave();

 protected:
  [[nodiscard]] const MediaInfoData& media() const OWL_LIFETIMEBOUND {
    return media_;
  }

 private:
  MediaInfoData media_;
};

}  // namespace owl::fileinfo

#endif  // OWL_FILEINFO_MEDIAINFOWINDOWMODEL_H

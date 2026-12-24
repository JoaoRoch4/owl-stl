// SPDX-License-Identifier: BSD-3-Clause

#include "owl/fileinfo/fileinfowindowmodel.h"

#include <algorithm>
#include <array>
#include <utility>

#include "owl/fileinfo/mediainfowindowmodel.h"

namespace owl::fileinfo {

namespace {

/** A text of the shot's and the field that shows it. */
struct TextField {
  Field field;
  std::optional<std::string> image::ImageInfoData::* text;
};

/** The Camera section, in its order. */
constexpr std::array kCamera{
    TextField{Field::kCameraMaker, &image::ImageInfoData::maker},
    TextField{Field::kCameraModel, &image::ImageInfoData::model},
    TextField{Field::kLens, &image::ImageInfoData::lens},
    TextField{Field::kExposureTime, &image::ImageInfoData::exposureTime},
    TextField{Field::kAperture, &image::ImageInfoData::aperture},
    TextField{Field::kIso, &image::ImageInfoData::iso},
    TextField{Field::kFocalLength, &image::ImageInfoData::focalLength},
    TextField{Field::kFocalLength35, &image::ImageInfoData::focalLength35},
    TextField{Field::kExposureBias, &image::ImageInfoData::exposureBias},
    TextField{Field::kExposureMode, &image::ImageInfoData::exposureMode},
    TextField{Field::kMetering, &image::ImageInfoData::metering},
    TextField{Field::kFlash, &image::ImageInfoData::flash},
    TextField{Field::kWhiteBalance, &image::ImageInfoData::whiteBalance},
    TextField{Field::kLightSource, &image::ImageInfoData::lightSource},
    TextField{Field::kSubjectDistance, &image::ImageInfoData::subjectDistance},
    TextField{Field::kScene, &image::ImageInfoData::scene},
    TextField{Field::kFocusPoint, &image::ImageInfoData::focusPoint},
    TextField{Field::kDigitalZoom, &image::ImageInfoData::digitalZoom},
    TextField{Field::kSerialNumber, &image::ImageInfoData::serialNumber},
};

/** The Place section's names, after its numbers. */
constexpr std::array kPlaceNames{
    TextField{Field::kSpot, &image::ImageInfoData::spot},
    TextField{Field::kCity, &image::ImageInfoData::city},
    TextField{Field::kRegion, &image::ImageInfoData::region},
    TextField{Field::kCountry, &image::ImageInfoData::country},
};

template <std::size_t N>
bool hasAny(const image::ImageInfoData& shot,
            const std::array<TextField, N>& all) {
  return std::ranges::any_of(
      all, [&](const TextField& one) { return (shot.*one.text).has_value(); });
}

}  // namespace

FileInfoWindowModel::FileInfoWindowModel(FileInfoData file)
    : file_(std::move(file)) {}

int FileInfoWindowModel::Show() {
  resetShown();
  ShowHeader();
  ShowFileSectionIfHave();
  return shown();
}

void FileInfoWindowModel::ShowHeader() {
  BeginSection(Section::kHeader);
  ShowTitle();
  ShowSubTitle();
  ShowType();
  ShowFileType();
  ShowFileExtension();
  EndSection();
}

void FileInfoWindowModel::ShowValue(Field field, const FieldValue& value) {
  ShowField(field, value);
  ++shown_;
}

void FileInfoWindowModel::ShowTitle() { ShowIfSet(Field::kTitle, file_.name); }

// A plain file has no subtitle: the header is its name and its chips.
void FileInfoWindowModel::ShowSubTitle() {}

void FileInfoWindowModel::ShowOrigin() {
  ShowIfSet(Field::kOrigin, file_.origin);
}

void FileInfoWindowModel::ShowType() { ShowValue(Field::kType, kind()); }

void FileInfoWindowModel::ShowFileType() {
  ShowIfSet(Field::kFileType, file_.fileType);
}

void FileInfoWindowModel::ShowFileExtension() {
  ShowIfSet(Field::kFileExtension, file_.extension);
}

void FileInfoWindowModel::ShowCreatedDate() {
  ShowIfSet(Field::kCreatedDate, file_.created);
}

void FileInfoWindowModel::ShowModDate() {
  ShowIfSet(Field::kModDate, file_.modified);
}

void FileInfoWindowModel::ShowLastAccessDate() {
  ShowIfSet(Field::kLastAccessDate, file_.accessed);
}

void FileInfoWindowModel::ShowSize() {
  if (file_.size)
    ShowValue(Field::kSize, static_cast<std::int64_t>(*file_.size));
}

void FileInfoWindowModel::ShowFolder() {
  ShowIfSet(Field::kFolder, file_.folder);
}

void FileInfoWindowModel::ShowPath() { ShowIfSet(Field::kPath, file_.path); }

void FileInfoWindowModel::ShowHidden() {
  // Only a hidden file says so: "Hidden: no" is no information.
  if (file_.hidden.value_or(false)) ShowValue(Field::kHidden, true);
}

bool FileInfoWindowModel::HasFileSection() const {
  return file_.origin || file_.created || file_.modified || file_.accessed ||
         file_.size || file_.folder || file_.path ||
         file_.hidden.value_or(false);
}

void FileInfoWindowModel::ShowFileSectionIfHave() {
  if (!HasFileSection()) return;
  BeginSection(Section::kFile);
  ShowOrigin();
  ShowSize();
  ShowFolder();
  ShowModDate();
  ShowCreatedDate();
  ShowLastAccessDate();
  ShowHidden();
  ShowPath();
  EndSection();
}

MediaInfoWindowModel::MediaInfoWindowModel(FileInfoData file,
                                           MediaInfoData media)
    : FileInfoWindowModel(std::move(file)), media_(std::move(media)) {}

void MediaInfoWindowModel::ShowTitle() {
  if (media_.title) {
    ShowValue(Field::kTitle, *media_.title);
  } else {
    FileInfoWindowModel::ShowTitle();
  }
}

void MediaInfoWindowModel::ShowSubTitle() {
  ShowIfSet(Field::kSubTitle, media_.subtitle);
}

void MediaInfoWindowModel::ShowCopyright() {
  ShowIfSet(Field::kCopyright, media_.copyright);
}

void MediaInfoWindowModel::ShowRating() {
  // 0 is "no rating" in every format that has one: never shown.
  if (media_.rating && *media_.rating > 0) {
    ShowValue(Field::kRating, static_cast<std::int64_t>(*media_.rating));
  }
}

void MediaInfoWindowModel::ShowColorLabel() {
  ShowIfSet(Field::kColorLabel, media_.colorLabel);
}

void MediaInfoWindowModel::ShowCreatorTool() {
  ShowIfSet(Field::kCreatorTool, media_.creatorTool);
}

bool MediaInfoWindowModel::HasCamera(const image::ImageInfoData& shot) {
  return hasAny(shot, kCamera);
}

bool MediaInfoWindowModel::HasPlace(const image::ImageInfoData& shot) {
  return shot.place || shot.altitude || shot.direction ||
         hasAny(shot, kPlaceNames);
}

void MediaInfoWindowModel::ShowCamera(const image::ImageInfoData& shot) {
  for (const TextField& one : kCamera) ShowIfSet(one.field, shot.*one.text);
}

void MediaInfoWindowModel::ShowPlace(const image::ImageInfoData& shot) {
  if (shot.place) ShowValue(Field::kCoordinates, &*shot.place);
  ShowIfSet(Field::kAltitude, shot.altitude);
  ShowIfSet(Field::kDirection, shot.direction);
  for (const TextField& one : kPlaceNames) {
    ShowIfSet(one.field, shot.*one.text);
  }
}

void MediaInfoWindowModel::ShowMetadata(const image::ImageInfoData& shot) {
  for (const image::Detail& detail : shot.details) {
    ShowValue(Field::kDetail, &detail);
  }
}

void MediaInfoWindowModel::ShowCameraIfHave(const image::ImageInfoData& shot) {
  if (!HasCamera(shot)) return;
  BeginSection(Section::kCamera);
  ShowCamera(shot);
  EndSection();
}

void MediaInfoWindowModel::ShowPlaceIfHave(const image::ImageInfoData& shot) {
  if (!HasPlace(shot)) return;
  BeginSection(Section::kPlace);
  ShowPlace(shot);
  EndSection();
}

void MediaInfoWindowModel::ShowMetadataIfHave(
    const image::ImageInfoData& shot) {
  if (shot.details.empty()) return;
  BeginSection(Section::kMetadata);
  ShowMetadata(shot);
  EndSection();
}

bool MediaInfoWindowModel::HasComment() const {
  return media_.comment.has_value();
}

bool MediaInfoWindowModel::HasTags() const { return !media_.tags.empty(); }

void MediaInfoWindowModel::ShowComment() {
  ShowIfSet(Field::kComment, media_.comment);
}

void MediaInfoWindowModel::ShowTagsSubMenu() {
  ShowValue(Field::kTags, &media_.tags);
}

/**
 * Shows the comment section only when the media has one. Template Method:
 * the decision flow lives here, while the check (HasComment) and the
 * drawing (ShowComment) are the concrete window's.
 */
void MediaInfoWindowModel::ShowCommentIfHave() {
  if (!HasComment()) return;
  BeginSection(Section::kComment);
  ShowComment();
  EndSection();
}

/**
 * Shows the tags only when the media has tags: the same Template Method as
 * ShowCommentIfHave.
 */
void MediaInfoWindowModel::ShowTagsSubMenuIfHave() {
  if (!HasTags()) return;
  BeginSection(Section::kTags);
  ShowTagsSubMenu();
  EndSection();
}

}  // namespace owl::fileinfo

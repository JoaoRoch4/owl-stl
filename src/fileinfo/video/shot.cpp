// SPDX-License-Identifier: BSD-3-Clause

#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <utility>

#include "owl/fileinfo/video/videoinfowindowmodel.h"

namespace owl::fileinfo::video {

namespace {

using image::ImageInfoData;

/** A container's tag that is a field of the shot, in lower case. */
struct ShotTag {
  std::string_view key;
  std::optional<std::string> ImageInfoData::* text;
};
constexpr std::array kShotTags{
    ShotTag{"com.apple.quicktime.make", &ImageInfoData::maker},
    ShotTag{"com.android.manufacturer", &ImageInfoData::maker},
    ShotTag{"make", &ImageInfoData::maker},
    ShotTag{"com.apple.quicktime.model", &ImageInfoData::model},
    ShotTag{"com.android.model", &ImageInfoData::model},
    ShotTag{"model", &ImageInfoData::model},
    ShotTag{"com.apple.quicktime.camera.lens_model", &ImageInfoData::lens},
};
/** The ones with the place, in ISO 6709. */
constexpr std::array<std::string_view, 3> kPlaceTags{
    "com.apple.quicktime.location.iso6709", "location", "location-eng"};

/** One tag into the field it is; false for one that is none. */
bool taken(ImageInfoData& shot, std::string key, const std::string& value) {
  // MP4 writes them small, Matroska in capitals.
  std::ranges::transform(key, key.begin(), [](char c) {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
  });
  if (std::ranges::contains(kPlaceTags, key)) {
    std::optional<double> altitude;
    const auto place = image::placeOf(value, &altitude);
    if (!place) return false;
    if (!shot.place) shot.place = place;
    if (!shot.altitude) shot.altitude = altitude;
    return true;
  }
  const auto known = std::ranges::find(kShotTags, key, &ShotTag::key);
  if (known == kShotTags.end()) return false;
  std::optional<std::string>& text = shot.*known->text;
  if (!text) text = value;
  return true;
}

}  // namespace

ImageInfoData shotOf(const VideoInfoData& video,
                     std::optional<ImageInfoData> exiv2) {
  ImageInfoData shot = exiv2 ? std::move(*exiv2) : ImageInfoData{};
  std::vector<image::Detail> details;
  for (const auto& [key, value] : video.tags.others) {
    if (taken(shot, key, value)) continue;
    details.push_back({.label = key, .value = value, .key = key});
  }
  // The container's own first; what both read, once.
  for (image::Detail& one : shot.details) {
    if (std::ranges::contains(details, one.value, &image::Detail::value)) {
      continue;
    }
    details.push_back(std::move(one));
  }
  shot.details = std::move(details);
  return shot;
}

}  // namespace owl::fileinfo::video

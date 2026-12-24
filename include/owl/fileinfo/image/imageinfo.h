// SPDX-License-Identifier: BSD-3-Clause
// owl::fileinfo::image: what a picture says of itself, read by Exiv2 (the
// user, 2026-12-24: "você podia adicionar mais campos que o exiv2 lê"): EXIF,
// IPTC, XMP and the camera makers' own notes, inside a JPEG, PNG, WebP, TIFF,
// a camera's raw file, HEIC, AVIF or JPEG XL.

#ifndef OWL_FILEINFO_IMAGE_IMAGEINFO_H
#define OWL_FILEINFO_IMAGE_IMAGEINFO_H

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "owl/fileinfo/file.h"

namespace owl::fileinfo::image {

/** Where a picture was taken, in degrees: north and east above zero. */
struct Place {
  double latitude = 0;
  double longitude = 0;
  friend bool operator==(const Place&, const Place&) = default;
};

/** One more thing read, in the library's own words. */
struct Detail {
  std::string label; /**< Exiv2's name for it: "White Balance". */
  std::string value; /**< Worded by Exiv2: "Daylight". */
  std::string key;   /**< Exif.CanonSi.WhiteBalance; FFmpeg's own name. */
  friend bool operator==(const Detail&, const Detail&) = default;
};

/**
 * What a picture keeps. A text is worded by Exiv2, which knows each maker's
 * codes: "1/125 s", "F1.8", "Yes, auto". A field the file doesn't have, or
 * says it doesn't know, is empty.
 */
struct ImageInfoData {
  std::optional<std::int64_t> width; /**< As stored, before orientation. */
  std::optional<std::int64_t> height;
  std::optional<std::string> orientation; /**< "right, top"; not "as is". */
  std::optional<std::string> colorSpace;
  std::optional<std::int64_t> iccProfile; /**< Its size in bytes. */
  std::optional<std::string> taken; /**< "2026-05-01 10:20:30", as shown. */
  std::optional<std::string> author;

  std::optional<std::string> maker;
  std::optional<std::string> model;
  std::optional<std::string> lens;
  std::optional<std::string> exposureTime;
  std::optional<std::string> aperture;
  std::optional<std::string> iso;
  std::optional<std::string> focalLength;
  std::optional<std::string> focalLength35; /**< On a 35 mm film. */
  std::optional<std::string> exposureBias;
  std::optional<std::string> exposureMode;
  std::optional<std::string> metering;
  std::optional<std::string> flash;
  std::optional<std::string> whiteBalance;
  std::optional<std::string> lightSource;
  std::optional<std::string> subjectDistance;
  std::optional<std::string> scene;
  std::optional<std::string> focusPoint;
  std::optional<std::string> digitalZoom;
  std::optional<std::string> serialNumber;

  std::optional<Place> place;
  std::optional<double> altitude;  /**< Metres; below the sea, negative. */
  std::optional<double> direction; /**< Where it looked, degrees from north. */
  std::optional<std::string> spot; /**< The place's name: a street, a park. */
  std::optional<std::string> city;
  std::optional<std::string> region; /**< A state, a province. */
  std::optional<std::string> country;

  /** What any media can carry: title, comment, rating, copyright... */
  MediaInfoData media;

  /**
   * Everything else in the file, in its order, but what is above, the
   * tags (readTags()) and what is no text (a thumbnail, a maker's block).
   */
  std::vector<Detail> details;
};

/**
 * A place written as ISO 6709 has it, as phones write it in a video:
 * "+37.7749-122.4194+010.500/"; its altitude goes into altitude, when it has
 * one. None for any other text, and for 0, 0, a phone with no GPS signal.
 */
[[nodiscard]] std::optional<Place> placeOf(
    std::string_view iso6709, std::optional<double>* altitude = nullptr);

/**
 * The picture, or the video's own notes (Exiv2 reads MP4, MOV, Matroska, AVI
 * and ASF too, when built with it), at location; std::nullopt for a URL (Exiv2
 * reads paths), when Exiv2 can't read the file, or without Exiv2. Never throws.
 * Only the metadata is read, no pixel.
 */
[[nodiscard]] std::optional<ImageInfoData> probe(std::string_view location);

}  // namespace owl::fileinfo::image

#endif  // OWL_FILEINFO_IMAGE_IMAGEINFO_H

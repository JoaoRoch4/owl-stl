// SPDX-License-Identifier: BSD-3-Clause

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <exiv2/easyaccess.hpp>
#include <exiv2/exif.hpp>
#include <exiv2/image.hpp>
#include <exiv2/iptc.hpp>
#include <exiv2/xmp_exiv2.hpp>
#include <set>
#include <string_view>
#include <utility>

#include "owl/fileinfo/image/imageinfo.h"
#include "owl/fileinfo/present.h"
#include "owl/fileinfo/source.h"
#include "owl/fileinfo/tags.h"
#include "xmp.h"

namespace owl::fileinfo::image {

namespace {

/** A long text is cut here: a detail is a line, not a page. */
constexpr std::size_t kMostText = 300;
/** Bytes past this are a block of a maker's, not a value. */
constexpr std::size_t kMostBytes = 64;
/** A raw file can have thousands. */
constexpr std::size_t kMostDetails = 500;

/**
 * What Exiv2's video readers tell that FFmpeg doesn't: who made it, and the
 * shot, from a camera's own atoms. The rest is the container's and the
 * streams', FFmpeg's to say; Exiv2 gets some of it wrong (a Matroska's EBML
 * version 1 as 72057594037927936, seen in 0.28.8).
 */
constexpr std::array<std::string_view, 36> kVideoWords{"Cinematographer",
                                                       "Commissioned",
                                                       "Contrast",
                                                       "CostumeDesigner",
                                                       "Country",
                                                       "DateTimeDigitized",
                                                       "DistributedBy",
                                                       "EditedBy",
                                                       "EncodedBy",
                                                       "ExposureProgram",
                                                       "FilterEffect",
                                                       "FirmwareVersion",
                                                       "GPSDateStamp",
                                                       "GPSSatellites",
                                                       "GPSTimeStamp",
                                                       "Information",
                                                       "LensType",
                                                       "LocationInfo",
                                                       "MusicBy",
                                                       "Organization",
                                                       "Performers",
                                                       "PictureControlName",
                                                       "ProducedBy",
                                                       "Producer",
                                                       "ProductionDesigner",
                                                       "ProductionStudio",
                                                       "Rated",
                                                       "Requirements",
                                                       "Saturation",
                                                       "Sharpness",
                                                       "SongWriter",
                                                       "SourceCredits",
                                                       "Starring",
                                                       "TimeZone",
                                                       "ToningEffect",
                                                       "WrittenBy"};

/** text cut at kMostText, never inside a UTF-8 letter. */
std::string cut(std::string text) {
  if (text.size() <= kMostText) return text;
  std::size_t end = kMostText;
  constexpr unsigned kContinues = 0x80;
  constexpr unsigned kTopBits = 0xC0;
  while (end > 0 &&
         (static_cast<unsigned char>(text[end]) & kTopBits) == kContinues) {
    --end;
  }
  text.resize(end);
  return text + "…";
}

/** A picture's metadata, and which of it was already told. */
class Reading {
 public:
  explicit Reading(const Exiv2::Image& image)
      : exif_(image.exifData()),
        iptc_(image.iptcData()),
        xmp_(image.xmpData()) {}

  using Finder = Exiv2::ExifData::const_iterator (*)(const Exiv2::ExifData&);
  /** What find gives, looking in every maker's own place for it. */
  std::optional<std::string> easy(Finder find) { return told(find(exif_)); }

  /** The first of keys, in Exiv2's words, whatever its kind. */
  template <typename... Key>
  std::optional<std::string> first(Key... keys) {
    std::optional<std::string> text;
    ((text ? void() : void(text = one(keys))), ...);
    return text;
  }

  /** Exif's key itself; the end when it isn't there. */
  const Exiv2::Exifdatum* exif(const char* key) {
    const auto at = exif_.findKey(Exiv2::ExifKey(key));
    if (at == exif_.end()) return nullptr;
    told_.insert(key);
    return &*at;
  }

  std::vector<Detail> rest() const {
    std::vector<Detail> details;
    for (const Exiv2::Exifdatum& datum : exif_) {
      if (datum.groupName() == "Thumbnail") continue;
      add(details, datum, datum.print(&exif_));
    }
    for (const Exiv2::Iptcdatum& datum : iptc_) {
      add(details, datum, datum.print());
    }
    for (const Exiv2::Xmpdatum& datum : xmp_) {
      // The tags are readTags()'s.
      if (datum.groupName() == kOwlXmpPrefix ||
          datum.key() == "Xmp.dc.subject") {
        continue;
      }
      if (datum.groupName() == "audio" ||
          (datum.groupName() == "video" &&
           !std::ranges::contains(kVideoWords, datum.tagName()))) {
        continue;
      }
      add(details, datum, textOf(datum));
    }
    return details;
  }

 private:
  /**
   * A property as people read it: an array's items by commas, a text in its
   * default language. Empty for a structure, whose parts come after it.
   */
  static std::string textOf(const Exiv2::Xmpdatum& datum) {
    switch (datum.typeId()) {
      case Exiv2::langAlt:
        return datum.toString(0);
      case Exiv2::xmpBag:
      case Exiv2::xmpSeq:
      case Exiv2::xmpAlt: {
        std::string all;
        for (std::size_t i = 0; i < datum.count(); ++i) {
          if (i > 0) all += ", ";
          all += datum.toString(i);
        }
        return all;
      }
      default: {
        std::string text = datum.print();
        return text.starts_with("type=\"") ? std::string() : text;
      }
    }
  }

  std::optional<std::string> told(Exiv2::ExifData::const_iterator at) {
    if (at == exif_.end()) return std::nullopt;
    auto text = presentText(at->print(&exif_));
    if (text) told_.insert(at->key());
    return text;
  }

  std::optional<std::string> one(const char* name) {
    const std::string key(name);
    std::optional<std::string> text;
    if (key.starts_with("Exif.")) {
      return told(exif_.findKey(Exiv2::ExifKey(key)));
    }
    if (key.starts_with("Iptc.")) {
      const auto at = iptc_.findKey(Exiv2::IptcKey(key));
      if (at != iptc_.end()) text = presentText(at->print());
    } else {
      const auto at = xmp_.findKey(Exiv2::XmpKey(key));
      if (at != xmp_.end()) text = presentText(textOf(*at));
    }
    if (text) told_.insert(key);
    return text;
  }

  template <typename Datum>
  void add(std::vector<Detail>& details, const Datum& datum,
           const std::string& raw) const {
    if (details.size() >= kMostDetails || told_.contains(datum.key())) return;
    const std::string label = datum.tagLabel();
    // A code no one named, or where another block starts: no information.
    if (label.empty() || label.starts_with("0x") ||
        datum.tagName().ends_with("Tag") || datum.tagName() == "MakerNote") {
      return;
    }
    const auto type = datum.typeId();
    if ((type == Exiv2::undefined || type == Exiv2::unsignedByte) &&
        datum.size() > kMostBytes) {
      return;
    }
    auto text = presentText(raw);
    if (!text || std::ranges::any_of(*text, [](char c) {
          return static_cast<unsigned char>(c) < ' ' && c != '\n' &&
                 c != '\t' && c != '\r';
        })) {
      return;
    }
    details.push_back(
        {.label = label, .value = cut(std::move(*text)), .key = datum.key()});
  }

  const Exiv2::ExifData& exif_;
  const Exiv2::IptcData& iptc_;
  const Exiv2::XmpData& xmp_;
  std::set<std::string, std::less<>> told_;
};

/** A field Exiv2 finds wherever each maker keeps it. */
struct Easy {
  std::optional<std::string> ImageInfoData::* text;
  Reading::Finder find;
};
const std::array kEasy{
    Easy{&ImageInfoData::maker, &Exiv2::make},
    Easy{&ImageInfoData::model, &Exiv2::model},
    Easy{&ImageInfoData::lens, &Exiv2::lensName},
    Easy{&ImageInfoData::exposureTime, &Exiv2::exposureTime},
    Easy{&ImageInfoData::aperture, &Exiv2::fNumber},
    Easy{&ImageInfoData::iso, &Exiv2::isoSpeed},
    Easy{&ImageInfoData::focalLength, &Exiv2::focalLength},
    Easy{&ImageInfoData::exposureBias, &Exiv2::exposureBiasValue},
    Easy{&ImageInfoData::exposureMode, &Exiv2::exposureMode},
    Easy{&ImageInfoData::metering, &Exiv2::meteringMode},
    Easy{&ImageInfoData::flash, &Exiv2::flash},
    Easy{&ImageInfoData::whiteBalance, &Exiv2::whiteBalance},
    Easy{&ImageInfoData::lightSource, &Exiv2::lightSource},
    Easy{&ImageInfoData::subjectDistance, &Exiv2::subjectDistance},
    Easy{&ImageInfoData::scene, &Exiv2::sceneMode},
    Easy{&ImageInfoData::focusPoint, &Exiv2::afPoint},
    Easy{&ImageInfoData::serialNumber, &Exiv2::serialNumber},
};

/** The same, as Exiv2's video readers name them. */
struct VideoWord {
  std::optional<std::string> ImageInfoData::* text;
  const char* key;
};
constexpr std::array kVideoShot{
    VideoWord{&ImageInfoData::maker, "Xmp.video.Make"},
    VideoWord{&ImageInfoData::model, "Xmp.video.Model"},
    VideoWord{&ImageInfoData::lens, "Xmp.video.LensModel"},
    VideoWord{&ImageInfoData::exposureTime, "Xmp.video.ExposureTime"},
    VideoWord{&ImageInfoData::aperture, "Xmp.video.FNumber"},
    VideoWord{&ImageInfoData::iso, "Xmp.video.ISO"},
    VideoWord{&ImageInfoData::focalLength, "Xmp.video.FocalLength"},
    VideoWord{&ImageInfoData::exposureBias, "Xmp.video.ExposureCompensation"},
    VideoWord{&ImageInfoData::metering, "Xmp.video.MeteringMode"},
    VideoWord{&ImageInfoData::whiteBalance, "Xmp.video.WhiteBalance"},
};

/** Degrees, minutes and seconds as degrees; none for what isn't a number. */
std::optional<double> degrees(const Exiv2::Exifdatum* at) {
  if (at == nullptr) return std::nullopt;
  double value = 0;
  double unit = 1;
  for (std::size_t i = 0; i < std::min<std::size_t>(at->count(), 3); ++i) {
    value += static_cast<double>(at->toFloat(i)) / unit;
    unit *= 60;
  }
  if (!std::isfinite(value)) return std::nullopt;
  return value;
}

bool says(const Exiv2::Exifdatum* at, char letter) {
  return at != nullptr && at->toString().starts_with(letter);
}

void readPlace(Reading& reading, ImageInfoData& image) {
  const auto latitude = degrees(reading.exif("Exif.GPSInfo.GPSLatitude"));
  const auto longitude = degrees(reading.exif("Exif.GPSInfo.GPSLongitude"));
  const bool south = says(reading.exif("Exif.GPSInfo.GPSLatitudeRef"), 'S');
  const bool west = says(reading.exif("Exif.GPSInfo.GPSLongitudeRef"), 'W');
  // 0, 0 is a camera with no signal, not the Gulf of Guinea.
  if (latitude && longitude && (*latitude != 0 || *longitude != 0) &&
      *latitude <= 90 && *longitude <= 180) {
    image.place = Place{.latitude = south ? -*latitude : *latitude,
                        .longitude = west ? -*longitude : *longitude};
  }
  if (const auto* at = reading.exif("Exif.GPSInfo.GPSAltitude")) {
    const auto metres = static_cast<double>(at->toFloat());
    const auto* below = reading.exif("Exif.GPSInfo.GPSAltitudeRef");
    if (std::isfinite(metres)) {
      image.altitude =
          below != nullptr && below->toInt64() == 1 ? -metres : metres;
    }
  }
  if (const auto* at = reading.exif("Exif.GPSInfo.GPSImgDirection")) {
    const auto north = static_cast<double>(at->toFloat());
    if (std::isfinite(north)) image.direction = north;
  }
  // A phone's video, by Exiv2's video readers.
  if (!image.place) {
    if (const auto written = reading.first("Xmp.video.GPSCoordinates")) {
      image.place = placeOf(*written, &image.altitude);
    }
  }
  image.spot =
      reading.first("Iptc.Application2.SubLocation", "Xmp.iptc.Location");
  image.city = reading.first("Iptc.Application2.City", "Xmp.photoshop.City");
  image.region =
      reading.first("Iptc.Application2.ProvinceState", "Xmp.photoshop.State");
  image.country =
      reading.first("Iptc.Application2.CountryName", "Xmp.photoshop.Country");
}

/** "2026:05:01 10:20:30" with dashes in the date, as everyone writes it. */
std::optional<std::string> readTaken(Reading& reading) {
  auto taken = reading.first(
      "Exif.Photo.DateTimeOriginal", "Exif.Photo.DateTimeDigitized",
      "Xmp.exif.DateTimeOriginal", "Xmp.photoshop.DateCreated");
  if (!taken) return taken;
  if (taken->starts_with("0000")) return std::nullopt;
  if (taken->size() >= 10 && (*taken)[4] == ':' && (*taken)[7] == ':') {
    (*taken)[4] = (*taken)[7] = '-';
  }
  if (const auto zone = reading.first("Exif.Photo.OffsetTimeOriginal")) {
    *taken += ' ' + *zone;
  }
  return taken;
}

void readMedia(Reading& reading, MediaInfoData& media) {
  media.title = reading.first("Xmp.dc.title", "Iptc.Application2.Headline",
                              "Iptc.Application2.ObjectName");
  media.comment =
      reading.first("Exif.Photo.UserComment", "Exif.Image.ImageDescription",
                    "Xmp.dc.description", "Iptc.Application2.Caption");
  media.copyright = reading.first("Exif.Image.Copyright", "Xmp.dc.rights",
                                  "Iptc.Application2.Copyright");
  media.colorLabel = reading.first("Xmp.xmp.Label");
  media.creatorTool =
      reading.first("Exif.Image.Software", "Xmp.xmp.CreatorTool");
  if (const auto stars = reading.first("Xmp.xmp.Rating", "Exif.Image.Rating");
      stars && stars->size() == 1 && stars->front() >= '1' &&
      stars->front() <= '5') {
    media.rating = stars->front() - '0';
  }
}

ImageInfoData read(const Exiv2::Image& file) {
  Reading reading(file);
  ImageInfoData image;
  image.width = presentPositive(static_cast<std::int64_t>(file.pixelWidth()));
  image.height = presentPositive(static_cast<std::int64_t>(file.pixelHeight()));
  for (const Easy& one : kEasy) image.*one.text = reading.easy(one.find);
  for (const VideoWord& one : kVideoShot) {
    std::optional<std::string>& text = image.*one.text;
    if (!text) text = reading.first(one.key);
  }
  if (const auto* at = reading.exif("Exif.Image.Orientation");
      at != nullptr && at->toInt64() > 1) {
    image.orientation = reading.first("Exif.Image.Orientation");
  }
  if (const auto* at = reading.exif("Exif.Photo.DigitalZoomRatio");
      at != nullptr && at->toFloat() > 1) {
    image.digitalZoom = reading.first("Exif.Photo.DigitalZoomRatio");
  }
  image.focalLength35 = reading.first("Exif.Photo.FocalLengthIn35mmFilm");
  image.colorSpace = reading.first("Exif.Photo.ColorSpace");
  if (file.iccProfileDefined()) {
    image.iccProfile =
        presentPositive(static_cast<std::int64_t>(file.iccProfile().size()));
  }
  image.author = reading.first("Exif.Image.Artist", "Xmp.dc.creator",
                               "Iptc.Application2.Byline");
  image.taken = readTaken(reading);
  readPlace(reading, image);
  readMedia(reading, image.media);
  image.details = reading.rest();
  return image;
}

}  // namespace

std::optional<ImageInfoData> probe(std::string_view location) {
  if (isUrl(location)) return std::nullopt;
  exiv2::setUp();
  try {
    const Exiv2::Image::UniquePtr file =
        Exiv2::ImageFactory::open(std::string(location), /*useCurl=*/false);
    file->readMetadata();
    return read(*file);
  } catch (const std::exception&) {
    // Exiv2's Error among them: a file it doesn't know, or a broken one.
    return std::nullopt;
  }
}

}  // namespace owl::fileinfo::image

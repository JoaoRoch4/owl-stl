// SPDX-License-Identifier: BSD-3-Clause

// The vocabulary between an info window model (owl::fileinfo) and the
// UI that draws it: the sections, the fields, and a field's raw value. The
// model decides what exists and in what order; the UI words and formats
// each field (translated, with its locale), so the same model serves a Qt
// window, a terminal or an editor.

#ifndef OWL_FILEINFO_FIELD_H
#define OWL_FILEINFO_FIELD_H

#include <chrono>
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

#include "owl/fileinfo/file.h"
#include "owl/fileinfo/image/imageinfo.h"
#include "owl/fileinfo/present.h"
#include "owl/fileinfo/video/videoinfo.h"

namespace owl::fileinfo {

/** The window's sections, in the order Show() opens them. */
enum class Section {
  kHeader,    /**< Title, subtitle and the type chips. */
  kVideo,     /**< The video stream. */
  kColor,     /**< Pixels, colour and HDR. */
  kTracks,    /**< Audio, subtitle and data tracks. */
  kMovie,     /**< The movie's and the series' tags. */
  kContainer, /**< The container: duration, chapters, attachments. */
  kPicture,   /**< A picture's size, date and author. */
  kCamera,    /**< What took it, and how. */
  kPlace,     /**< Where it was taken. */
  kComment,
  kTags,
  kMetadata, /**< All else the file says of itself. */
  kFile,     /**< What the file system knows. */
};

/** Every field a model can show; each is one Show*() of the interfaces. */
enum class Field {
  // Header (FileInfoWindowModel).
  kTitle,
  kSubTitle,
  kType, /**< Kind. */
  kFileType,
  kFileExtension,
  // File.
  kOrigin,
  kCreatedDate,
  kModDate,
  kLastAccessDate,
  kSize,
  kFolder,
  kPath,
  kHidden,
  // Shared by media (MediaInfoWindowModel).
  kCopyright,
  kRating,
  kColorLabel,
  kCreatorTool,
  kComment,
  kTags, /**< const std::vector<std::string>*. */
  // Video: the container.
  kContainerType,
  kDuration,
  kOverallBitRate,
  kCreationTime,
  kChapter, /**< One per chapter: const video::Chapter*. */
  kAttachment,
  kProgram,
  kEncryption,
  kTimecode,
  // Video: the movie's tags.
  kArtist,
  kDirector,
  kComposer,
  kAlbumArtist,
  kShow,
  kSeason,
  kEpisode,
  kNetwork,
  kSynopsis,
  kGenre,
  kReleaseDate,
  kCoverArt, /**< const video::Cover*. */
  // Video: the stream.
  kVideoCodec,
  kCodecTag,
  kCodecProfile,
  kCodecLevel,
  kResolution, /**< Dimensions. */
  kAspectRatio,
  kFrameRate,
  kVariableFrameRate,
  kFrameCount,
  kScanType,
  kVideoBitRate,
  kRotation,
  kStereo3D,
  kSpherical,
  // Video: pixels, colour and HDR.
  kPixelFormat,
  kBitDepth,
  kChromaSubsampling,
  kChromaLocation,
  kColorRange,
  kColorPrimaries,
  kTransfer,
  kColorMatrix,
  kIccProfile, /**< Its size in bytes. */
  kHdrFormat,
  kMasteringDisplay,
  kMaxCll,
  kMaxFall,
  kDolbyVision,
  // Video: the other tracks, one field each.
  kAudioTrack,
  kSubtitleTrack,
  kDataTrack,
  // Picture (image::ImageInfoWindowModel).
  kTaken,
  kOrientation,
  kColorSpace,
  // Camera: a picture's, or a phone's video's.
  kCameraMaker,
  kCameraModel,
  kLens,
  kExposureTime,
  kAperture,
  kIso,
  kFocalLength,
  kFocalLength35,
  kExposureBias,
  kExposureMode,
  kMetering,
  kFlash,
  kWhiteBalance,
  kLightSource,
  kSubjectDistance,
  kScene,
  kFocusPoint,
  kDigitalZoom,
  kSerialNumber,
  // Place.
  kCoordinates, /**< const image::Place*. */
  kAltitude,
  kDirection,
  kSpot,
  kCity,
  kRegion,
  kCountry,
  // Metadata, one a datum: const image::Detail*, which has its own label.
  kDetail,
};

/** A picture's size. */
struct Dimensions {
  std::int64_t width = 0;
  std::int64_t height = 0;
  friend constexpr bool operator==(const Dimensions&,
                                   const Dimensions&) = default;
};

/**
 * A field's raw value: a number, a text, a time, or a pointer into the
 * model's data (valid while Show() runs) for what the UI lays out itself
 * (a track, a chapter, the tags).
 */
using FieldValue = std::variant<
    std::string, std::int64_t, double, bool, Fraction, Dimensions,
    std::chrono::microseconds, std::chrono::system_clock::time_point, Kind,
    video::ScanType, video::ColorRange, video::HdrFormat,
    const std::vector<std::string>*, const video::Chapter*,
    const video::Attachment*, const video::Program*, const video::Cover*,
    const video::MasteringDisplay*, const video::DolbyVision*,
    const video::AudioTrack*, const video::SubtitleTrack*,
    const video::DataTrack*, const image::Place*, const image::Detail*>;

}  // namespace owl::fileinfo

#endif  // OWL_FILEINFO_FIELD_H

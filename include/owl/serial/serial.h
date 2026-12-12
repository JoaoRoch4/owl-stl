// SPDX-License-Identifier: BSD-3-Clause

// owl::serial: a struct to bytes and back, and the bytes to a file and back,
// for the OwlView, the maestro and apps to come (the user, 2026-12-12: "uma
// lib proprietaria" for the app's saving, "Usa binario em vez de json").
// The format is MessagePack (reflect-cpp's rfl::msgpack): it keeps every
// field's name, so a struct that gains or loses a field still reads the
// files written before (rfl::DefaultIfMissing). JSON is only for reading by
// eye (toText). A file is written whole or not at all: a temporary beside
// it, synced, then renamed over it. Nothing here locks: the caller picks the
// thread.

#ifndef OWL_SERIAL_SERIAL_H
#define OWL_SERIAL_SERIAL_H

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <rfl.hpp>
#include <rfl/json.hpp>
#include <rfl/msgpack.hpp>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include "owl/serial/chrono.h"

namespace owl::serial {

/** Why reading or writing failed. */
enum class ErrorKind {
  kMissing,      /**< No such file, or no folder for it. */
  kUnreadable,   /**< Not this struct in MessagePack. */
  kNoSpace,      /**< The disk is full. */
  kNoPermission, /**< Not allowed to read or write there. */
  kOther,        /**< Anything else the system said. */
};

/** A failure, with what the library or the system said. */
struct Error {
  ErrorKind kind = ErrorKind::kOther;
  std::string message;
};

/** Who may read a written file. */
enum class Access {
  kShared,    /**< 0644: the default. */
  kOwnerOnly, /**< 0600: for secrets (keys, cookies). */
};

/**
 * What writeFile() adds to a file's name for the temporary it writes
 * first. A leftover one (the app killed before the rename) is never read.
 */
inline constexpr std::string_view kTempSuffix = ".owl-tmp";

/** What load() adds to a file's name when it moves an unreadable one aside. */
inline constexpr std::string_view kBadSuffix = ".bad";

namespace internal {

/** The ErrorKind of an errno value. */
inline ErrorKind kindOf(int error) {
  switch (error) {
    case ENOENT:
    case ENOTDIR:
      return ErrorKind::kMissing;
    case ENOSPC:
    case EDQUOT:
      return ErrorKind::kNoSpace;
    case EACCES:
    case EPERM:
    case EROFS:
      return ErrorKind::kNoPermission;
    default:
      return ErrorKind::kOther;
  }
}

/** An Error from errno, saying what was being done to which path. */
inline Error systemError(int error, std::string_view doing,
                         const std::filesystem::path& path) {
  return {.kind = kindOf(error),
          .message = std::string(doing) + " " + path.string() + ": " +
                     std::generic_category().message(error)};
}

/** path with suffix appended to its name. */
inline std::filesystem::path withSuffix(const std::filesystem::path& path,
                                        std::string_view suffix) {
  std::filesystem::path out = path;
  out += suffix;
  return out;
}

}  // namespace internal

/** value as MessagePack bytes. */
template <class T>
[[nodiscard]] std::vector<std::byte> toBytes(const T& value) {
  const std::vector<char> chars = rfl::msgpack::write(value);
  const std::span<const std::byte> bytes = std::as_bytes(std::span(chars));
  return {bytes.begin(), bytes.end()};
}

/**
 * A T from MessagePack bytes; a field the bytes lack takes its default.
 * kUnreadable when they are not a T.
 */
template <class T>
[[nodiscard]] std::expected<T, Error> fromBytes(
    std::span<const std::byte> bytes) {
  auto read =
      rfl::msgpack::read<T, rfl::DefaultIfMissing>(bytes.data(), bytes.size());
  if (!read) {
    return std::unexpected(Error{.kind = ErrorKind::kUnreadable,
                                 .message = read.error().what()});
  }
  return std::move(*read);
}

/** value as JSON, to read by eye (a log, a debug view): never stored. */
template <class T>
[[nodiscard]] std::string toText(const T& value) {
  return rfl::json::write(value);
}

/**
 * bytes into path, whole or not at all: a temporary beside it (named with
 * kTempSuffix), written, synced, renamed over path, and the folder synced.
 * On a failure the temporary is removed and path is left as it was.
 */
[[nodiscard]] inline std::expected<void, Error> writeFile(
    const std::filesystem::path& path, std::span<const std::byte> bytes,
    Access access = Access::kShared) {
  const std::filesystem::path temp = internal::withSuffix(path, kTempSuffix);
  const mode_t mode = access == Access::kOwnerOnly ? 0600 : 0644;
  const int fd = ::open(temp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC,
                        mode);
  if (fd < 0) return std::unexpected(internal::systemError(errno, "create", temp));
  // A temporary left by an earlier run may have kept other permissions.
  int error = ::fchmod(fd, mode) == 0 ? 0 : errno;
  std::size_t written = 0;
  while (error == 0 && written < bytes.size()) {
    const ssize_t n =
        ::write(fd, bytes.subspan(written).data(), bytes.size() - written);
    if (n < 0) {
      if (errno == EINTR) continue;
      error = errno;
    } else {
      written += static_cast<std::size_t>(n);
    }
  }
  if (error == 0 && ::fsync(fd) != 0) error = errno;
  if (::close(fd) != 0 && error == 0) error = errno;
  if (error == 0 && ::rename(temp.c_str(), path.c_str()) != 0) error = errno;
  if (error != 0) {
    ::unlink(temp.c_str());
    return std::unexpected(internal::systemError(error, "write", path));
  }
  // The rename itself on the disk: the folder synced (best effort).
  const std::filesystem::path folder =
      path.has_parent_path() ? path.parent_path() : ".";
  const int dir = ::open(folder.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
  if (dir >= 0) {
    ::fsync(dir);
    ::close(dir);
  }
  return {};
}

/** value into path as MessagePack, by writeFile(). */
template <class T>
[[nodiscard]] std::expected<void, Error> save(const std::filesystem::path& path,
                                              const T& value,
                                              Access access = Access::kShared) {
  const std::vector<std::byte> bytes = toBytes(value);
  return writeFile(path, bytes, access);
}

/**
 * The T in path. kMissing when there is no file. An unreadable one is moved
 * aside (renamed with kBadSuffix, over an older one) and gives kUnreadable,
 * so the next save() doesn't destroy what might still be rescued.
 */
template <class T>
[[nodiscard]] std::expected<T, Error> load(const std::filesystem::path& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    const int error = errno;
    return std::unexpected(internal::systemError(error, "open", path));
  }
  const std::vector<char> chars{std::istreambuf_iterator<char>(in),
                                std::istreambuf_iterator<char>()};
  if (in.bad()) {
    return std::unexpected(Error{.kind = ErrorKind::kOther,
                                 .message = "read " + path.string()});
  }
  in.close();
  auto value = fromBytes<T>(std::as_bytes(std::span(chars)));
  if (!value) {
    std::error_code ignored;
    std::filesystem::rename(path, internal::withSuffix(path, kBadSuffix),
                            ignored);
    value.error().message = path.string() + ": " + value.error().message;
  }
  return value;
}

}  // namespace owl::serial

#endif  // OWL_SERIAL_SERIAL_H

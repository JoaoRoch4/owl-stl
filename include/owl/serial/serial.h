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
//
// Only the templates live here: writeFile() and the errno helpers are
// compiled once into libowl-serial.a (src/serial/serial.cpp), at -O3 (the user,
// 2026-12-12: "compila o owlstl para um .a").

#ifndef OWL_SERIAL_SERIAL_H
#define OWL_SERIAL_SERIAL_H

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
ErrorKind kindOf(int error);

/** An Error from errno, saying what was being done to which path. */
Error systemError(int error, std::string_view doing,
                  const std::filesystem::path& path);

/** path with suffix appended to its name. */
std::filesystem::path withSuffix(const std::filesystem::path& path,
                                 std::string_view suffix);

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
    return std::unexpected(
        Error{.kind = ErrorKind::kUnreadable, .message = read.error().what()});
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
[[nodiscard]] std::expected<void, Error> writeFile(
    const std::filesystem::path& path, std::span<const std::byte> bytes,
    Access access = Access::kShared);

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
    return std::unexpected(
        Error{.kind = ErrorKind::kOther, .message = "read " + path.string()});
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

// SPDX-License-Identifier: BSD-3-Clause

// owl::serial's code that isn't a template: the atomic write and the errno
// helpers, compiled once into libowl-serial.a (the user, 2026-12-12: "compila
// o owlstl para um .a").

#include "owl/serial/serial.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <system_error>

namespace owl::serial {

namespace internal {

/** The ErrorKind of an errno value. */
ErrorKind kindOf(int error) {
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
Error systemError(int error, std::string_view doing,
                  const std::filesystem::path& path) {
  return {.kind = kindOf(error),
          .message = std::string(doing) + " " + path.string() + ": " +
                     std::generic_category().message(error)};
}

/** path with suffix appended to its name. */
std::filesystem::path withSuffix(const std::filesystem::path& path,
                                 std::string_view suffix) {
  std::filesystem::path out = path;
  out += suffix;
  return out;
}

}  // namespace internal

std::expected<void, Error> writeFile(const std::filesystem::path& path,
                                     std::span<const std::byte> bytes,
                                     Access access) {
  const std::filesystem::path temp = internal::withSuffix(path, kTempSuffix);
  const mode_t mode = access == Access::kOwnerOnly ? 0600 : 0644;
  const int fd =
      ::open(temp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, mode);
  if (fd < 0)
    return std::unexpected(internal::systemError(errno, "create", temp));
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

}  // namespace owl::serial

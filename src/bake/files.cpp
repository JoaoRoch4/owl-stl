// SPDX-License-Identifier: BSD-3-Clause

#include "owl/bake/files.h"

#include <cerrno>
#include <cstddef>
#include <cstdio>
#include <expected>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <system_error>

#include "owl/model/model.h"

namespace owl::bake {

namespace {

/** A C file, closed with the last of it: it reads into bytes with no cast. */
using File = std::unique_ptr<std::FILE, decltype([](std::FILE* file) {
                               static_cast<void>(std::fclose(file));
                             })>;

std::unexpected<model::Error> failed(const std::filesystem::path& path,
                                     int why) {
  return std::unexpected(model::Error{
      .message = path.string() + ": " +
                 std::error_code(why, std::generic_category()).message()});
}

}  // namespace

BytesResult readFile(const std::filesystem::path& path) {
  std::error_code why;
  const auto size = std::filesystem::file_size(path, why);
  if (why) return failed(path, why.value());
  const File file(std::fopen(path.string().c_str(), "rb"));
  if (!file) return failed(path, errno);
  model::Bytes bytes(size);
  if (std::fread(bytes.data(), 1, bytes.size(), file.get()) != bytes.size()) {
    return failed(path, errno != 0 ? errno : EIO);
  }
  return bytes;
}

Done writeFile(const std::filesystem::path& path,
               std::span<const std::byte> bytes) {
  File file(std::fopen(path.string().c_str(), "wb"));
  if (!file) return failed(path, errno);
  if (std::fwrite(bytes.data(), 1, bytes.size(), file.get()) != bytes.size()) {
    return failed(path, errno);
  }
  // What was still waiting is written by the close, which can fail too.
  if (std::fclose(file.release()) != 0) return failed(path, errno);
  return {};
}

}  // namespace owl::bake

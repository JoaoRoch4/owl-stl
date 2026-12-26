// SPDX-License-Identifier: BSD-3-Clause

// owl-textures: pictures made an app's textures, and nothing else (the
// user, 2026-12-26: "Cria um executalvel separa pra quando for só comprimir
// as texturas"). README.md, in this folder, has examples.
//
//   owl-textures <picture>... [-o <folder>] [--light | --float]
//
// Each picture (JPEG, PNG or EXR) becomes a .ktx2 of the same name, beside it
// or in the folder. An EXR's numbers are taken as they are, as Poly Haven's
// are, the colors' too; with --light they are colors in linear light. With
// --float they are kept whole, in half floats: for light brighter than white,
// as a sky's, since it takes 32 times the memory.

#include <cstddef>
#include <exception>
#include <filesystem>
#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "owl/bake/files.h"
#include "owl/bake/pictures.h"
#include "owl/image/exr.h"
#include "owl/model/model.h"

namespace {

using owl::bake::Done;
using owl::model::Bytes;
using owl::model::Error;

int run(std::span<const std::string_view> words) {
  std::vector<std::filesystem::path> pictures;
  std::optional<std::filesystem::path> folder;
  auto values = owl::image::ExrValues::kNumbers;
  bool floats = false;
  bool wrong = false;
  for (std::size_t i = 0; i < words.size(); ++i) {
    const std::string_view word = words[i];
    if (word == "-o" && i + 1 < words.size()) {
      folder = words[++i];
    } else if (word == "--light") {
      values = owl::image::ExrValues::kLight;
    } else if (word == "--float") {
      floats = true;
    } else if (word.starts_with('-')) {
      wrong = true;
    } else {
      pictures.emplace_back(word);
    }
  }
  if (wrong || pictures.empty()) {
    std::cerr
        << "owl-textures <picture>... [-o <folder>] [--light | --float]\n";
    return 2;
  }

  const auto made = [&](const Bytes& file) {
    return floats ? owl::bake::floatsOf(file)
                  : owl::bake::readPicture(file, values)
                        .and_then(&owl::bake::textureOf);
  };
  // One that fails doesn't stop the others.
  int failures = 0;
  for (const std::filesystem::path& picture : pictures) {
    std::filesystem::path to = picture;
    to.replace_extension(".ktx2");
    if (folder) to = *folder / to.filename();
    const Done done =
        owl::bake::readFile(picture)
            .and_then([&](const Bytes& file) {
              return made(file).transform_error([&](const Error& error) {
                return Error{.message =
                                 picture.string() + ": " + error.message};
              });
            })
            .and_then([&](const Bytes& ktx2) {
              return owl::bake::writeFile(to, ktx2).transform([&] {
                std::cout << to.string() << ": " << ktx2.size() / 1024
                          << " KiB\n";
              });
            });
    if (!done) {
      std::cerr << done.error().message << '\n';
      ++failures;
    }
  }
  return failures == 0 ? 0 : 1;
}

}  // namespace

int main(int argc, char* argv[]) {
  try {
    const std::span given(argv, static_cast<std::size_t>(argc));
    const std::vector<std::string_view> words(given.begin() + 1, given.end());
    return run(words);
  } catch (const std::exception& error) {  // Out of memory, most likely.
    std::cerr << error.what() << '\n';
    return 1;
  }
}
